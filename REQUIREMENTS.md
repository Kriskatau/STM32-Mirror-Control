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
- Monitor motor current.
- Move automatically to a requested X and Y position.
- Store up to three mirror positions in non-volatile memory.
- Restore saved positions with an accuracy of ±10 ADC units.
- Implement electrical and logical diagnostics, including short to ground, short to battery and open circuit where supported by hardware.
- Support PC communication through a virtual COM port.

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

The Stage I assignment allows heater or turn indicator functionality. The choice of accessory functionality within Stage I is not confirmed.

### Mirror heater

- Heater control.
- Electrical diagnostics.

### Turn indicator

- PWM brightness control from 0 to 100%.
- Configurable ON and OFF durations from 0 to 1000 ms.
- Communication command:

```text
TURNINDC,PWM,T_ON,T_OFF,CRC,ACNT\r\n
```

CRC and alive counter are bonus requirements.

## Hardware information

- STM32 microcontroller, exact model unconfirmed.
- VNH7070/7100 motor drivers proposed in the preliminary schematic.
- Two DC motors with a shared terminal in the preliminary schematic.
- Two analog position feedback signals.
- Eight buttons: UP, DOWN, LEFT, RIGHT, MEM_SAVE, MEM_SET, HEATER, BLINKER.
- Final pin mapping, current-sense circuitry, ADC configuration, timers, communication interface and NVM implementation are pending hardware confirmation.

Preliminary hardware information does not constitute a confirmed hardware configuration. Do not invent pin assignments or electrical parameters.

## Software constraints

- Use the C language and STM32 HAL libraries.
- Use a modular software architecture.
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
- Stage I functional demonstration of manual and automatic positioning, PWM motor control, ADC feedback, position memory, supported diagnostics, PC communication and the selected accessory functionality.

These are Student 2 software deliverables for Stage I. Technical documentation explains the software design, interfaces, algorithms, operation and functional test results. Automotive-standard compliance reports and certification deliverables are excluded. GitHub tags, commits and pushes remain subject to the approved milestone and explicit approval rules.
