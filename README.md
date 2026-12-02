# Automotive Side Mirror Control

Stage I, Semester VII – Electrical Machines and Drives (EMZ), university project using C, STM32 HAL, STM32CubeIDE and STM32CubeMX. Student 1 owns hardware design; this repository covers Student 2 software and documentation. Stage II automotive-standard compliance/certification is excluded.

The portable implementation has seven core modules: buttons, mirror, memory, diagnostics, communication, blinker and main, plus a minimal heater module. It uses a cooperative loop, fixed storage and one small board interface. Turn indicator control remains the primary additional assignment functionality; the heater is an extra feature. CRC, alive counter, cybersecurity and PC GUI are deferred.

## Host tests

```sh
sh Tests/run.sh
SANITIZE=1 sh Tests/run.sh
```

A C11 compiler is required. The runner enables strict warnings and creates/removes its executable in a temporary directory. The single test file includes small board fakes; there is no external test framework.

Host validation for this revision: all eleven test groups passed with Apple Clang 21 under strict C11 warnings, and again with AddressSanitizer/UndefinedBehaviorSanitizer. All ten headers also passed standalone/repeated-include syntax checks and a combined reverse-order include check. Tests include the 249/250 ms axis-switch boundary, reversals, cancellation, wraparound, faults during transitions and configurable manual direction mapping. All motion tests use unavailable current feedback and no current thresholds; position/timeout/electrical-fault shutdown tests remain active. These are software simulation results; board validation is pending.

## Confirmed hardware limitation

The electrical schematic is final and currently being assembled. Motor current feedback through the VNH driver CS pins will not be implemented. **The original assignment's motor current monitoring requirement is not implemented due to the hardware design.** Software overcurrent detection is disabled, no current thresholds are configured, and unavailable current feedback does not prevent movement. Both current validity fields remain UNAVAILABLE; their numeric fields are unused, not measured zeros.

Position feedback validation, travel limits, motion timeout, no-progress detection, shared-terminal restrictions and safe motor shutdown remain active. Electrical diagnostics are retained only where connected hardware signals support them; CS-dependent diagnoses cannot be inferred. These protections do not replace the missing current measurement or establish software overcurrent protection.

## Firmware integration

There is no STM32 project or working board backend yet. Use Student 1's final schematic, confirm its software integration details, configure the peripherals in CubeMX, and implement `Hardware/Inc/board.h` in Hardware/Src. Keep the application coordinator in `App/Src/app_main.c`, separate from CubeMX-generated `Core/Src/main.c`. From CubeMX main USER CODE sections, initialize safe hardware and call `app_init` with confirmed limits/debounce. Start ADC acquisition and keep motors stopped while obtaining a complete, synchronized initial X/Y group with valid, fresh readings and usable driver status. Only after these readiness checks pass, begin repeated `app_step` calls using the same millisecond clock as feedback. If initial acquisition is invalid or unavailable, remain in startup readiness processing with motors stopped; do not enter normal application processing. No current acquisition/readiness check is required, because CS feedback is absent. No guessed pin, electrical, ADC or timing settings are supplied.

Motion drives one axis at a time, gives manual X priority, runs automatic X then Y, and stops on supported faults. Axis changes hold both motors in the verified safe stop state for at least 250 ms using elapsed-time checks. Direction reversals use the same 250 ms safe stop transition. Repeated stop calls do not restart the timer and changed requests cannot shorten an active interval. Manual input cancels automatic positioning. Three NVM positions and the ±10 ADC-unit positioning requirement are retained. Available board/driver electrical protection must be verified during hardware integration; software has no current-based protection.

Position feedback is available through **CN7-28 and CN7-30**. Confirm which is X/Y and the STM32 ADC channels during integration. Positions and targets stay in raw ADC units; ±10 ADC units remains the positioning tolerance. No user calibration mode or automatic endpoint calibration is required. Measure safe ADC travel limits and the physical direction mapping on the actual mirror before enabling motion. Supply those limits and per-axis `positive_button_increases_adc` settings (RIGHT for X, UP for Y) to `app_init`; board code separately maps increasing/decreasing ADC direction to verified electrical outputs. These mappings remain configurable, with no board defaults or endpoint-sweep algorithm.

## Controls and protocol

- Directional buttons move while held. Opposite buttons cancel that axis.
- Slot 1 is selected by default. SW5 short press cycles slots 1–3 on release; holding for 2000 ms saves once to the selected slot and does not also cycle. Save works only while idle with valid feedback; rejected saves are not queued or repeatedly retried.
- SW6 recalls the selected position through automatic positioning. Software APIs still use zero-based slot indices.
- SW7 toggles the extra mirror heater ON/OFF. It starts OFF. Supported diagnostic/output failures command OFF, latch a heater fault and report telemetry error 16 until initialization. Unsupported diagnostic signals remain unavailable.
- `MIR,YYYY,XXXX,0\r\n` requests an ADC-unit target.
- The blinker starts disabled with defaults of 100% PWM, 500 ms ON and 500 ms OFF. SW8 can enable it immediately without a PC command; enabling starts an ON phase. These are logical application settings, not a hardware PWM frequency.
- `TURNINDC,PWM,T_ON,T_OFF,0,0\r\n` enables/restarts the blinker; PWM is 0..100 and times are 0..1000 ms. SW8 (BLINKER) toggles the last settings. Zero ON is off; zero OFF is steady on; both zero is off.
- Telemetry is sent every 1000 ms when transport accepts it: `YYYY,XXXX,ERROR_CNT,ERR_0,...,ERR_N\r\n`; no faults gives `YYYY,XXXX,0\r\n`. The notation `\r\n` means actual carriage return and line feed.

After resolving the cause of a fault, reset the board as the initial user-facing recovery method. The board repeats initialization and initial ADC readiness checks; it does not resume a cancelled automatic movement. `app_rearm` remains an internal test/integration helper, with no user button or serial command assigned. Startup accuracy is required, but startup target and activation rules remain unresolved until the teacher confirms the intended behavior. No automatic startup target is invented. Heater switching and diagnostic signals also await hardware confirmation; no pins or electrical thresholds are assumed. Actual positioning accuracy and electrical behavior require board tests; host tests alone cannot establish them.

See AGENTS.md for project rules, REQUIREMENTS.md for assignment scope and ARCHITECTURE.md for module contracts, NVM format, fault reporting, test coverage and remaining integration decisions. Technical documentation, functional test results, demonstration, HEX and approved milestone publication remain deliverables.
