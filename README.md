# Cabin Fever

A virtual car climate system you can break on purpose. A C++ controller heats and cools a simulated cabin, a Qt screen drives it over CAN frames, and a crash tester runs thousands of random drives looking for one that breaks a safety rule.

**[Live Demo](https://wondeng.github.io/cabinfever/)**

[![Cabin Fever demo](guide/demo.gif)](https://wondeng.github.io/cabinfever/)

## Try it

On a Mac:

```
brew install cmake ninja qt
./run.sh
```

The browser version is in `docs/`, served by GitHub Pages. The same C++ and Qt code runs in both.

Turn the climate on, then unplug a sensor while it is heating.

### Engineer mode (native build)

Switch from Driver to Engineer in the top bar to see the actual controller outputs, coil temperature, front/rear sensor readings and requested setpoint over the last 60 seconds. The animated cabin is driven by the same messages as the driver screen. Inject a fault and watch the controller state and event log change.

The CAN trace retains the latest 256 frames at the screen endpoint. Filter by direction or message type, or click a row to freeze the display and inspect all eight bytes, rolling counter and checksum. Freeze does not stop the car. TX means a send attempt; it does not prove delivery. RX PASS means the screen's status/output decoder accepted the frame; other or rejected RX frames are counted as ignored. This is not a physical CAN bus load measurement.

The published browser binary is rebuilt separately with `tools/build_web.sh`.

## What it does

* **Climate control:** a state machine with six states, and PI control that reaches 21 C from 5 C in about 23 simulated seconds with 0.6 C of overshoot
* **Fails safely:** a lost sensor, two sensors that disagree, or a cut CAN bus all shut off the heat, and the screen explains what happened
* **Honest screen:** old readings are hidden, never shown as if they were live
* **Crash tester:** 10,000 random drives, or 333 simulated hours, in about a second. A failing drive is shrunk to the fewest events that still cause it, then saved so you can watch it

## Run the parts separately

The car and the screen can also be two programs that only share CAN frames.

```
./build/climate_node      # terminal 1: the car
./build/cabin_screen      # terminal 2: the screen
```

## Test it

```
./build/test_controller         # what the controller promises
./build/crash_tester 10000      # hunt for a drive that breaks it
./build/climate_node --replay failure.drive    # watch a drive it found
./build/climate_node --log run.csv             # record a run to graph
```

During a replay, read the target from terminal 1. The number on the screen is the screen's own setting.

## How it fits together

```
Qt screen  <== CAN frames ==>  virtual car
                                 climate_controller   decides
                                 cabin_model          physics
crash tester  runs the same controller and physics with no clock and no screen
```

* `core/climate_controller.cpp` is the state machine, faults and control loop
* `core/protocol.cpp` packs CAN frames with a counter and a SAE J1850 checksum
* `core/bus.cpp` carries frames in memory, over a local socket, or over SocketCAN on Linux
* `core/scenario.cpp` holds the random drives and the safety rules
* `ui/` is the screen

[DECISIONS.md](DECISIONS.md) explains why it works the way it does.

## Limits

The cabin is a simple two mass thermal model, not a real vehicle. Timings are from a desktop computer, not automotive hardware. SocketCAN support compiles but has not been tested on a real CAN interface.
