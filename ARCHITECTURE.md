# Software Architecture — Simplified Stage I Design

## Scope and design decisions

Only Stage I, Semester VII – Electrical Machines and Drives (EMZ), is in scope. This is a two-student university project: Student 1 owns electrical schematics and hardware design; Student 2 owns software, functional software tests, integration on confirmed hardware and technical documentation. This repository covers Student 2 work.

This revision supersedes the earlier M0 proposal for three formal software layers. Keep the separation between portable logic and physical I/O, but use seven core C modules, a minimal extra heater module and one small `board.h` boundary. There is no RTOS, heap allocation, generic driver framework, configurable scheduler or asynchronous transaction framework. Each module has fixed state and short functions called from a cooperative loop.

The turn indicator remains the primary selected assignment accessory. The heater is a small extra feature. CRC, alive counter, cybersecurity and PC graphical interface work are deferred. Virtual COM communication remains required. Stage II, automotive-standard compliance testing/documentation and certification are excluded. Functional testing, electrical/logical diagnostics, technical documentation and a working demonstration remain required.

## Modules and dependencies

| Module | Responsibility | Dependencies |
| --- | --- | --- |
| buttons | Debounce logical raw button inputs; provide held states, one-update press/release edges and press duration. | Standard C only. |
| mirror | Own IDLE/MANUAL/AUTOMATIC/FAULT state; choose one axis/direction/duty; perform target positioning and motion supervision. | buttons types, diagnostics, shared types. |
| memory | Cache three positions; encode, validate, write and read back small NVM records. | board NVM functions, shared types. |
| diagnostics | Check feedback validity/age, travel bounds, raw current thresholds, driver readiness and supported electrical fault signals. | Shared types; confirmed limits supplied at initialization. |
| communication | Assemble bounded CRLF lines, validate MIR/TURNINDC commands, format error telemetry and schedule it every 1000 ms. | Shared types and fault mask. |
| blinker | Calculate PWM duty from brightness and ON/OFF phase using elapsed time. | Shared types. |
| heater | Toggle heater state, command OFF at startup and on supported diagnostic/output faults. | board.h. |
| main | Initialize modules, read inputs, process commands/buttons, supervise motion, perform stopped saves, apply outputs and send telemetry. | The other modules and board.h. |

`App/Inc/app_types.h` retains the useful shared types from the initial headers. ADC values have unsigned storage without assuming a particular ADC resolution/range. Motor directions mean increasing or decreasing feedback; physical polarity belongs to board integration. Logical PWM duty is 0..100 percent, not a timer register value.

`Hardware/Inc/board.h` replaces the separate acquisition, motor, PWM, storage, transport, heater and time-service interfaces. The earlier files contained declarations only; no working algorithms were discarded. New board functions use standard C data, not HAL types or peripheral handles. CubeMX `main` and board code may call HAL directly. Application modules do not include HAL headers.

## File structure

```text
App/Inc/    app_types.h buttons.h mirror.h memory.h diagnostics.h
            communication.h blinker.h heater.h app_main.h
App/Src/    buttons.c mirror.c memory.c diagnostics.c
            communication.c blinker.c heater.c app_main.c
Hardware/Inc/board.h
Hardware/Src/                 (STM32 board implementation pending)
Tests/test_application.c      (assertions and small fake board in one file)
Tests/run.sh                  (host build/run, temporary executable)
```

No separate fake/test framework is needed. The earlier empty Tests/fakes and Tests/application directories are removed. `App/Src/app_main.c` exposes `app_init` and `app_step`; it does not define another firmware entry point. CubeMX's generated `Core/Src/main.c` will call them from USER CODE sections after peripheral initialization and the readiness sequence below. Generated files must not be edited outside USER CODE sections without explicit instruction.

## Execution and initialization

1. After hardware confirmation, configure HAL/peripherals through CubeMX, with the circuit's verified safe reset/stop states.
2. Call `app_init` with confirmed mirror limits, duty and debounce time. It stops both motors, commands the heater and blinker OFF, selects user slot 1, initializes module state and loads three NVM records. Invalid motion parameters leave motion disabled.
3. Start ADC acquisition. Keep motors stopped in non-blocking startup readiness processing until a complete synchronized initial X/Y group is available, both position readings are valid and fresh, and driver status is usable. If initial feedback is invalid/unavailable, stay in readiness processing rather than calling normal application processing. Current feedback must also be valid for an axis before it is allowed to move.
4. Only after readiness passes, repeatedly call `app_step(now_ms)` with the same wrapping millisecond clock used for feedback timestamps. No application delay or polling wait is used.
5. Each step reads/debounces buttons, obtains a coherent ADC/diagnostic snapshot, stops on faults, parses at most 64 received bytes, handles memory buttons, updates mirror control, applies a single motor request, updates blinker duty and heater state/diagnostics and queues due telemetry.

A board feedback read copies one complete synchronized X/Y acquisition group, with sequence number, capture time, validity and current readings attributable to the motors. Unsupported electrical diagnoses are marked unavailable; a supported but invalid diagnostic blocks motion. The board must establish current/driver freshness relative to the published group. Never mix ADC cycles or substitute a guessed current reading. Whether acquisition uses DMA or interrupts, and the actual trigger/channel skew, remain hardware decisions.

The board copies a complete telemetry message into its own fixed TX buffer before returning OK; it retains no application pointer. BUSY means retry the latest telemetry on the next loop without waiting or building a queue. The first telemetry is due 1000 ms after initialization, with subsequent messages 1000 ms after successful enqueue; a busy transport can delay delivery. Sustained congestion must be fixed in board integration. RX loss discards through the next newline without resetting the telemetry clock.

NVM operations are small immediate record reads/writes, not an asynchronous framework. Saves occur only while idle with both motors stopped and valid feedback. BUSY rejects the operation without starting it; the user may retry. The board write must be bounded and durable before returning OK, followed by readback verification. If the confirmed NVM cannot meet supervision and serial timing, revise this boundary before using it on the board; a simple signature does not make flash programming non-blocking. Application motion/phase algorithms remain non-blocking.

## Mirror behavior and protection

- Only one axis may move. Simultaneous valid manual requests give X priority. Opposite buttons cancel that axis request. Release stops manual movement.
- RIGHT/UP request increasing X/Y feedback; LEFT/DOWN request decreasing feedback. Board polarity/wiring must implement these logical directions correctly.
- A valid manual movement cancels automatic movement. Releasing it does not resume the old target.
- Automatic movement selects X first, then Y. Axes within 10 ADC units of the target are skipped. Both final errors must be at most 10 ADC units. A new complete feedback group after stopping is required before reporting completion following movement.
- Fixed duty is a simple initial policy, supplied from hardware validation. Actual overshoot, settling and repeatability must be measured and duty adjusted to demonstrate accuracy. The stopping tolerance alone is not proof of board accuracy.
- Axis changes and reversals issue a stop request for a loop iteration. The board must also enforce the actual circuit-specific stop state and transition interval with elapsed-time checks. A loop iteration is not an electrical dead-time guarantee.
- The shared motor terminal means one coordinated motor output function owns the entire output combination. It must keep the inactive motor stationary and implement a verified truth table; never treat outputs as independent bridges.
- Motion is inhibited on invalid/stale position feedback, out-of-range readings, missing active-axis current feedback, overcurrent, driver failure or supported electrical faults. Short-to-ground, short-to-battery and open-circuit detection are reported only where hardware supports them.
- Mirror control also stops on lack of progress or overall movement timeout. No timeout or electrical threshold has an invented default. Current/driver hardware protection must cover faults faster than the cooperative loop can handle.
- Motion faults latch FAULT and cancel targets. The initial user-facing recovery method is to resolve the fault cause and reset the board, repeating initialization and initial ADC readiness checks without resuming the old target. `app_rearm` remains an internal test/integration helper requiring usable feedback/driver status and released direction buttons; no user rearm gesture or command is assigned.

Accurate positioning at startup remains mandatory. The target/source and activation behavior are unresolved functional requirements pending teacher confirmation. The code exposes `app_request_position` for the eventual startup policy, but does not choose a startup target or move automatically during initialization. Selecting user slot 1 by default is only a memory UI setting, not an instruction to restore it at startup. Once clarified, startup uses the same protected X-then-Y path and ±10 ADC-unit criterion.

## Three-position memory and buttons

There are three user slots numbered 1..3, represented internally by indices 0..2. User slot 1 is selected at startup. `app_select_memory_slot` remains available for direct zero-based selection.

- SW1–SW4 provide the four directional movement inputs.
- SW5 (`BUTTON_MEM_SAVE`) cycles 1 → 2 → 3 → 1 only on short-press release, before 2000 ms of debounced press duration.
- Holding SW5 for at least 2000 ms attempts one save of the current pair to the selected slot while idle with valid feedback and both motors stopped. If the threshold is first observed on release, it is still a long press. A one-press flag prevents repeated saves and prevents cycling on release, even if saving fails or is rejected. No save is queued during movement.
- SW6 (`BUTTON_MEM_SET`) press requests automatic recall of the selected slot. A long-save event takes priority if SW6 is pressed in the same update; a short SW5 release selects the next slot before a simultaneous recall.
- SW7 (`BUTTON_HEATER`) and SW8 (`BUTTON_BLINKER`) toggle their outputs once per debounced press.

The 2000 ms threshold is a confirmed user-interface decision, not an electrical parameter. Invalid/uninitialized slots do not cause motion. Recalled positions pass through the same confirmed travel-limit checks as serial targets.

Each record is 16 bytes: a four-byte format/version marker (`0x4D495201`), X uint32, Y uint32 and a 32-bit FNV-1a checksum over the first 12 bytes, all little endian. This is a small data-integrity check, not the deferred serial CRC bonus. Corrupt records are unavailable; write/readback failure invalidates the affected cache slot. Other slots remain independent. Actual addresses, erase granularity, endurance and power-loss behavior require the chosen NVM backend and board tests.

## Serial protocol and blinker

Commands remain `MIR,YYYY,XXXX,CRC\r\n` and `TURNINDC,PWM,T_ON,T_OFF,CRC,ACNT\r\n`. Fields are unsigned decimal; CRC and ACNT must be present as numeric placeholders (use 0) but integrity/alive validation is deferred. Commands require exact field counts and CRLF, and reject negative numbers, integer overflow and oversized lines. Invalid commands do not change targets or blinker settings. Travel ranges are checked in mirror; brightness is 0..100 and durations are 0..1000 ms.

TURNINDC enables the blinker and restarts its ON phase. BLINKER press toggles output enable; it uses the most recently accepted settings. At startup, defaults are 100% PWM brightness, 500 ms ON and 500 ms OFF, with output disabled. SW8 works without a preceding PC command and enabling starts a fresh ON phase. These confirmed application defaults do not select a hardware timer or PWM carrier frequency. Zero ON means always off; zero OFF with nonzero ON means steady output; both zero means off. Timing uses arithmetic phase updates, not a catch-up loop or delays.

Telemetry is `YYYY,XXXX,ERROR_CNT,ERR_0,...,ERR_N\r\n`. ERROR_CNT counts distinct reported fault IDs; the no-error message is `YYYY,XXXX,0\r\n`. IDs are the app_types enumeration: 1 invalid feedback, 2 stale feedback, 3 implausible position, 4 invalid target, 5 no progress, 6 motion timeout, 7 overcurrent, 8 short to ground, 9 short to battery, 10 open circuit, 11 driver, 12 storage, 13 communication, 14 blinker, 15 initialization, 16 heater. ID 4 is reserved for explicit target reporting; rejected serial targets currently report communication fault 13. Motion faults remain until explicit rearm; storage errors clear after a successful save; communication, blinker and heater errors remain until initialization. Four-digit positions have minimum width, with no truncation. Invalid position fields use zero with an accompanying feedback fault; stale readings retain their values with a stale fault.

## Extra heater

`heater.c` holds only ON/OFF and fault flags. `heater_init` actively commands OFF. A debounced SW7 press toggles the requested state; holding the button does not repeat. The loop calls `heater_update` to read basic electrical diagnostic states and apply the output through two small board functions, `board_set_heater` and `board_read_heater_diagnostics`.

Short-to-ground, short-to-battery and open-circuit signals are used only if confirmed hardware supplies them under valid detection conditions. Unsupported diagnostics return UNAVAILABLE; supported but unusable/stale diagnostics return INVALID. An active/invalid supported signal or failed output write latches a heater fault, commands OFF and prevents toggle-based restart until initialization. After resolving the heater fault, the user resets the board; the heater starts OFF again. Telemetry reports the generic heater fault ID 16. The board must leave the output OFF when a write fails. No temperature model, electrical thresholds, pins or new serial commands are introduced.

Heater faults are local to the extra feature and do not change mirror motion permission. Any need to stop motors because of a shared heater supply fault requires confirmation of the actual circuit. Turn indicator control remains the primary additional assignment function.

## Essential tests and remaining integration

Run `sh Tests/run.sh`; use `SANITIZE=1 sh Tests/run.sh` for host address/undefined-behavior checks. One test executable covers debounce/duration, manual arbitration/cancellation, X-then-Y control and tolerance, shared-terminal stop requests, current/electrical faults, stale feedback, progress/deadlines, memory persistence/corruption, parser bounds/recovery, telemetry scheduling/backpressure, blinker timing, default memory slot, SW5 short/long gestures (including wraparound and rejected saves), SW6 recall, SW7/SW8 toggles, immediate SW8 activation using default 500/500 ms timing without PC commands, heater startup/diagnostic shutdown and main-loop integration. Fixture numbers are synthetic test values, never hardware defaults.

Board integration must confirm STM32 model/pins, shared-terminal output table and stop/reversal behavior, PWM frequency/polarity/duty, ADC resolution/reference/ranges/synchronization and skew, current sensing/scaling/thresholds, diagnostic capabilities and freshness, motion/debounce timing, serial transport/buffering, NVM write bounds and durability, heater switching/diagnostic signals and their valid detection conditions. These remain unconfigured until CubeMX integration and hardware/calibration confirmation with Student 1. Startup positioning policy remains pending teacher confirmation, and communication-loss behavior remains a functional decision. Initial user fault recovery is board reset after resolving the fault cause. An accepted autonomous move currently continues through PC silence under local supervision; no unconfirmed communication watchdog is added.

Student 2 still provides detailed software/interface explanations, functional test results, user instructions, a compiled HEX when hardware is buildable, Wiki/version documentation and a demonstration of all Stage I functions, including startup positioning once clarified. Host simulations cannot establish electrical safety, actual ADC synchronization, NVM power-loss integrity or ±10-unit mechanical accuracy. Validate these on the board with Student 1. Git commits/pushes remain restricted to approved milestones with explicit approval; this simplification does not authorize either.
