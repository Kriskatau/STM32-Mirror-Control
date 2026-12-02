# Project: Automotive Side Mirror Control

University course project developed in C for STM32 using STM32 HAL libraries, STM32CubeIDE and STM32CubeMX.

## Stage and responsibility scope

Only Stage I (Semester VII – Electrical Machines and Drives / EMZ) is in scope.

The two-student team divides responsibilities as follows:

- Student 1: Electrical schematic and hardware design.
- Student 2: Software architecture, embedded software implementation and software documentation, including functional software testing and demonstration support.

Work in this repository covers only Student 2 responsibilities. Hardware design remains Student 1's responsibility; confirmed hardware information is an input to software design and board integration. Software integration and functional tests on confirmed hardware remain in scope.

Stage II (automotive standards for design and manufacturing) is explicitly out of scope. Automotive-standard compliance testing, automotive-standard compliance documentation and certification activities are excluded. This exclusion does not remove Stage I electrical/logical diagnostics, functional fault handling, functional software testing, technical documentation or demonstration requirements.

## Mandatory functional requirements

- Control two DC motors for horizontal (X) and vertical (Y) mirror movement.
- Support manual movement using four directional buttons.
- Use PWM-based motor control.
- Acquire position feedback for both axes using ADC.
- Support synchronized feedback acquisition.
- Monitor motor current — original assignment requirement, **not implemented due to the final hardware design**: VNH driver CS feedback is not connected.
- Move automatically to a requested X and Y position.
- Provide accurate positioning at startup. The startup target/source and activation behavior remain unresolved functional requirements pending teacher confirmation; startup positioning is not excluded or assumed to recall a particular slot.
- Store up to three mirror positions in non-volatile memory.
- Restore saved positions with an accuracy of ±10 ADC units.
- Implement electrical and logical diagnostics, including short to ground, short to battery and open circuit where supported by hardware.
- Support PC communication through a virtual COM port.

## Confirmed hardware limitation: no motor current sensing

The electrical schematic is final and currently being assembled. Motor current measurement through VNH CS pins will not be implemented. The original assignment's current monitoring requirement is therefore not met by this hardware/software implementation; this is a recorded limitation, not a claim of equivalent protection.

Current feedback is marked UNAVAILABLE, not fabricated as a valid zero or estimated measurement. Missing current feedback must not fault or inhibit movement. Software overcurrent detection is disabled and no current threshold configuration is required. Position feedback validity/freshness, travel limits, motion timeout, no-progress detection, shared-terminal restrictions and safe motor shutdown remain required. Preserve electrical diagnoses supported by connected signals; mark unsupported or CS-dependent diagnoses unavailable.

## Communication protocol

Transmit the following message every 1000 ms:

```text
YYYY,XXXX,ERROR_CNT,ERR_0,...,ERR_N\r\n
```

Receive mirror positioning commands:

```text
MIR,YYYY,XXXX,CRC\r\n
```

Y and X positions are expressed in ADC units. CRC validation is an optional bonus requirement. The `\r\n` notation represents carriage return and line feed terminators.

## Additional functionality

The turn indicator is selected as the primary Stage I additional functionality. A minimal mirror heater is included as an extra feature.

### Turn indicator

- PWM brightness control from 0 to 100%.
- Configurable ON and OFF durations from 0 to 1000 ms.
- Default settings are 100% PWM brightness, 500 ms ON and 500 ms OFF, with output disabled at startup. SW8 must enable blinking without a PC command and starts an ON phase.
- Communication command:

```text
TURNINDC,PWM,T_ON,T_OFF,CRC,ACNT\r\n
```

CRC and alive counter are deferred bonus requirements. Cybersecurity bonus features and a PC graphical interface are also deferred. Required virtual COM commands and telemetry remain mandatory.

For the mandatory implementation, CRC and ACNT fields remain unsigned decimal placeholders (use `0`) and are not checked for integrity or sequencing. Commands keep the specified CRLF-terminated format. PWM and timing ranges above are checked. Y/X fields are unsigned ADC-unit values; confirmed travel limits are checked before motion.

Telemetry reports ERROR_CNT as the number of distinct fault IDs in the message, not a lifetime event counter. No faults are represented by `YYYY,XXXX,0\r\n`. Fault IDs use the enumeration in App/Inc/app_types.h. Four digits is the minimum position width; larger values are not truncated. An unavailable position field is transmitted as zero together with a feedback fault, so zero alone must not be interpreted as valid feedback.

### Extra mirror heater

- SW7 toggles heater ON/OFF once per debounced press.
- The heater is OFF at startup; its previous ON state is not restored.
- Use supported hardware signals for basic electrical diagnostics, without invented thresholds or pin mappings.
- A supported active or invalid diagnostic, or output failure, commands the heater OFF and latches heater fault ID 16 until initialization. Unsupported signals remain unavailable and do not invent a fault.

## Physical button behavior

| Buttons | Function |
| --- | --- |
| SW1–SW4 | Four mirror movement directions. |
| SW5 short press | On debounced release before 2000 ms, cycle slot 1 → 2 → 3 → 1. |
| SW5 long press | At 2000 ms of debounced holding, attempt to save the current position once to the selected slot. If first observed on release, still treat it as long. Never also cycle. |
| SW6 | Recall the selected slot on a debounced press. |
| SW7 | Toggle heater ON/OFF on a debounced press. |
| SW8 | Toggle turn indicator ON/OFF on a debounced press, using the last configured settings. |

Select user slot 1 by default (software index 0). Saving remains allowed only while idle with valid feedback and stopped motors. A failed or rejected long-press save is not queued, retried while held or converted to a short press. Startup slot selection does not define the still-unresolved startup positioning target or activation policy.

## Hardware information

- STM32 microcontroller, exact model unconfirmed.
- VNH7070/7100 motor drivers were proposed in the preliminary schematic; exact software-facing part/configuration details still require confirmation from the final schematic.
- Two DC motors with the shared-terminal restrictions retained for software integration.
- Two analog position feedback signals available through CN7-28 and CN7-30. Their X/Y assignment and STM32 ADC channel mapping remain to be confirmed.
- Eight buttons: UP, DOWN, LEFT, RIGHT, MEM_SAVE, MEM_SET, HEATER, BLINKER.
- Final schematic confirmed and hardware being assembled. VNH CS current feedback is not implemented.
- Software pin mapping, position ADC configuration, timers, communication interface, supported diagnostic signals and NVM implementation remain pending CubeMX/software integration confirmation.

Schematic finality does not assign unreviewed software peripheral settings, measured ADC travel limits or physical direction mapping. Do not invent pin assignments, electrical parameters or current readings; current sensing is absent, not a pending configuration item.

## Software constraints

- Use the C language and STM32 HAL libraries.
- Use a modular software architecture.
- Use buttons, mirror, memory, diagnostics, communication, blinker and main modules plus a minimal extra heater module, with a single small board interface for physical I/O. Use a cooperative loop, fixed storage and no RTOS or dynamic allocation.
- Run only one motor axis at a time; X has priority during simultaneous valid manual requests. Automatic positioning runs X then Y, and manual movement cancels it.
- On axis switching, hold both motors in the verified safe stop state for at least 250 ms using non-blocking elapsed-time checks. Direction reversals use the same safe 250 ms stop transition. Do not invent electrical output combinations.
- Use raw ADC position values and preserve ±10 ADC-unit positioning tolerance. No user calibration mode or automatic endpoint calibration is required. Safe ADC travel limits and physical direction mapping remain configurable until measured on the actual mirror.
- Buttons provide debounce, press/release events and press duration. Debounce time is supplied after hardware confirmation.
- During firmware integration, start normal application processing only after a complete synchronized initial X/Y ADC group is valid and fresh and driver status is usable. Keep motors stopped during startup readiness checks.
- After resolving a fault, board reset is the initial user-facing recovery method. Repeat initialization/readiness checks without resuming cancelled motion; the existing internal rearm helper has no user control assigned.
- Keep application logic non-blocking; avoid blocking delays in application logic.
- Separate application logic from hardware-dependent implementation.
- Keep code simple, readable, maintainable and suitable for a university project.
- Avoid unnecessary industrial complexity; architecture and verification must support Stage I functionality without introducing Stage II compliance work.
- Explain important implementation decisions.
- Discuss architectural decisions before implementation.
- Do not modify STM32CubeMX-generated files outside USER CODE sections unless explicitly requested.
- Perform Git commits and pushes only at approved project milestones and with explicit approval for the respective action.

## Deliverables

- Software architecture.
- Detailed module design.
- Algorithms and interface specifications.
- Source code.
- Functional software test specifications and test results, including software integration tests on confirmed hardware.
- User manual.
- Compiled HEX file.
- GitHub version tag and Wiki documentation.
- Stage I functional demonstration of manual and automatic positioning, accurate startup positioning once its target/activation rules are clarified, PWM motor control, ADC feedback, position memory, supported diagnostics, PC communication, turn indicator control and extra heater toggling/supported diagnostics.

These are Student 2 software deliverables for Stage I. Technical documentation explains the software design, interfaces, algorithms, operation and functional test results. Automotive-standard compliance reports and certification deliverables are excluded. GitHub tags, commits and pushes remain subject to the approved milestone and explicit approval rules.
