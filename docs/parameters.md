# Parameter domains and mapping

Use the parameter ID for storage and its label for display. Values use physical units. The descriptor records the default, legal range, endpoint inclusion and a suggested closed editor range.

| Parameter | Default | Static limits | Editor |
| --- | --- | --- | --- |
| Sine frequency | 440 Hz | Above 0 and below 192000 Hz | 20 to 20000 Hz, logarithmic |
| Sine amplitude | 0.1 | 0 to 1 inclusive | Linear |
| Gain multiplier | 1 | 0 to 4 inclusive | Linear |

The frequency ceiling also depends on the selected sample rate. At 48000 Hz the frequency must stay strictly below 24000 Hz. At 96000 Hz a 24000 Hz tone is valid. Intersect the slider with the current limit. Keep a numeric entry for valid values outside the slider.

Use accepts for the static domain. Use normalize for a slider position from 0 to 1. It returns no value outside the editor range. Denormalize reverses the mapping and rounds discrete controls to the nearest integer. A logarithmic midpoint is the geometric mean. The positive editor range allows the underlying frequency domain to approach zero.

The C++ descriptor uses doubles for numeric settings. Integer controls require whole values. Boolean values are 0 and 1. Enumerations use zero-based indices into unique choice IDs. Declare an explicit unit, including unitless where appropriate.

Call check_settings with the render specification and values in declaration order. It validates format, count and static domains before invoking any coupled validator. Validators must have no audio side effects. The JSON flag has_settings_validator indicates that static limits alone cannot certify the settings. Built-ins reuse the same C++ validators as prepare.

Both built-ins accept settings at preparation only. They expose no automation, modulation or smoothing. Block and sample update rates describe future processors.
