# Circuit

The final electrical schematic is stored in EMZ-kursova.pdf and the hardware is being assembled. Hardware design is maintained by Student 1; use the schematic as the reference for STM32 software integration.

Position feedback is available through CN7-28 and CN7-30; the software X/Y and ADC channel assignment must still be confirmed. Safe ADC travel limits and physical direction mapping remain configurable until measured on the actual mirror.

VNH driver CS current feedback is not implemented in the final hardware. Motor current monitoring and software overcurrent detection are therefore unavailable; software must not fabricate readings or require current thresholds.
