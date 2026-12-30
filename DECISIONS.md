# Decisions

**A lost sensor cuts the heat at once. A disagreement gets 3 seconds.** A missing reading is certain. Two sensors can differ for innocent reasons, since warm air reaches the front one first.

**Faults are latched.** A loose wire can come and go. If the heat came back by itself each time, the driver would never learn that something was wrong. Recovery needs the cause gone and the driver pressing Clear.

**Heating starts 0.8 C below the target but stops at the target.** With one shared threshold, the heater would flick on and off as the reading hovers around it.

**The band is 0.8 C, not 1.0 C.** With 1.0 C, 10,000 random drives passed but a run of 100,000 found one that failed: on a -18 C day the cabin loses heat so fast that it sagged past the comfort limit before the slower rear sensor noticed. With 0.8 C, 300,000 drives pass.

**The controller remembers its integral term while resting.** The first version cleared it each time the target was reached, so every new heating cycle started weak and the cabin sagged. The crash tester found this too.

**The integral term stops growing at full power.** Otherwise it builds up during the long warm up and carries the cabin past the target.

**The screen hides old temperatures.** After 500 ms without a fresh frame it says it lost contact. An old number shown as if it were live is worse than no number.

**Fresh command frames must move the counter forward.** A frozen sender can repeat the same valid frame forever, and delayed frames can arrive out of order. The car accepts the first valid command and then advances only by 1–127 positions modulo 256 (including rollover from 255 to 0). Rejected frames do not reset the command-age timer or change the echoed command counter. When fresh commands stop, the existing two-second timeout latches a fault. A restarting sender may need to advance back into the accepted window; a fault still requires an explicit fresh Clear command. This is a bounded freshness check, not protection against an attacker able to generate valid new counters.

**Test the wire, not just the controller.** Regression tests send encoded commands through the in-memory CAN pair and inspect the car's decoded status and output messages. They cover frozen frames, reordered frames, rollover, skipped frames, corruption, loss and latched recovery. The randomized scenario player still bypasses CAN; these tests complement it rather than replacing it.

**The controller has no clock.** Time arrives as an input. That makes every run repeatable, and lets 333 simulated hours run in about a second.

**The safety rules do not look inside the controller.** They only judge its outputs, so the tester cannot repeat the same mistake as the code it is testing.
