# Study guide

Read this next to the code. The goal is to be able to explain and change every part without help.

## The one minute version

The screen sends a command over CAN: "climate on, 21 degrees, fan 3." The controller compares that with two temperature sensors and decides how hard to heat or cool. A small physics model works out what the cabin does next. The new temperatures go back to the screen over CAN. This happens 20 times a second.

If something breaks, such as a sensor or the connection, the controller shuts off the heat and the screen says why.

## Read in this order

1. **`core/climate_types.h`** What goes into the controller and what comes out.
2. **`core/climate_controller.cpp`** The heart of the project. Read `step` first, then `checkFaults`, `chooseMode`, `nextState` and `drive`.
3. **`tests/test_controller.cpp`** Each test is one promise the controller makes.
4. **`core/cabin_model.cpp`** About 20 lines of physics.
5. **`core/protocol.cpp`** How values are packed into 8 byte CAN frames.
6. **`core/scenario.cpp`** Random drives. `checkRules` at the bottom is the list of safety rules.
7. **`core/crash_test.cpp`** Runs the drives and shrinks a failure.
8. **`ui/climate_client.cpp`**, then **`ui/Main.qml`** The bridge between C++ and the screen, then the screen itself.

## The five ideas to know cold

**State machine.** The controller is always in exactly one state: Off, Preconditioning, Heating, Cooling, Holding or Fault. `nextState` is the only place that chooses the next one, so there is one place to look when a transition is wrong.

**Hysteresis.** Start and stop at different temperatures. Heating starts at 20.2 and stops at 21.0. A home thermostat does the same thing.

**PI control.** The push is `kP * distance + learned_`. The first part is strong when far away and weak when close. Alone it can stop short in tough weather, because near the target its small push may only equal the heat leaking out. The second part slowly learns the extra push that is needed.

**Fail safe.** When unsure, choose the harmless action. Here that means no heating and no cooling, plus a clear message.

**Property testing and shrinking.** Instead of writing every case by hand, state rules that must always hold and let random drives hunt for a counterexample. Then delete events one by one while it still fails, which leaves the smallest bug report possible.

## Break it yourself

Make each change, run the tool, read what happens, then undo it with `git checkout core`. Rebuild each time with `cmake --build build`.

1. In the header, change `kMismatchSeconds` to `0.05f`. Run `./build/test_controller`. Which promise broke, and why does it matter in a real car?
2. In `nextState`, replace the latched fault line with `if (state_ == State::Fault) return State::Off;`. Run `./build/crash_tester`. How few events does it need to prove the bug?
3. In the header, set `kI` and `kCreep` to `0.0f`. Run `./build/test_controller`, then `./build/crash_tester`. The first still passes and the second fails. What does the random tester try that the hand written test does not?
4. In `drive`, remove `if (push < 1.0f)`. Compare the overshoot number before and after.
5. In `climate_client.cpp`, remove the counter check so any frame counts as fresh. Can you think of a failure that the screen would now miss?

## Then add something of your own

This is what turns it from a project you have into a project you built. Pick one:

1. **Dog Mode:** keep the climate on with the driver away, and show a message on the screen for people walking past.
2. **Low battery:** add a battery level that heating drains, and stop preconditioning below 20 percent.
3. **Defrost:** full heat and full fan aimed at the windshield, for 3 minutes, then back to normal.

Each needs a new command bit in the protocol, a change to the state machine, a test, and a button. That touches every layer.

## Questions to practice out loud

1. Walk me through what happens between pressing + and the air getting warmer.
2. What happens if the front sensor is unplugged while heating? Name the functions.
3. Why does the frame carry both a counter and a checksum? What does each one catch?
4. How do you know it is safe? What could your tests still miss?
5. How would this change on a real microcontroller?
6. What did you use AI for, and what did you do yourself?

For question 4, a good answer admits the limits: the physics is simplified, both sensors could drift together, and a relay stuck on would keep heating no matter what the software says.
