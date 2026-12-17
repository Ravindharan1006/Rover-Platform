# Autonomous Rover with 3-DOF Motion Platform

An integrated robotics project combining a two-wheel BLDC skid-steering
rover with a three-actuator motion platform. The rover uses an
ArduPilot-compatible Pixhawk flight controller and an Arduino-based PWM
interface. The motion platform uses an Arduino controller and a
MAVLink-based interface from a companion computer.

> **Project status:** Rover control is operational. Pixhawk-to-Arduino
> MAVLink control for the motion platform is under restoration and
> testing. Update this status as integration progresses.

## Project overview

The system consists of two related subsystems:

1.  **Autonomous rover:** Pixhawk generates left- and right-side motor
    commands. An Arduino Uno R4 reads the PWM signals and interfaces
    with the BLDC motor controllers.
2.  **3-DOF motion platform:** A Pixhawk/companion-computer MAVLink link
    sends motion commands to an Arduino controller. The Arduino
    calculates three actuator displacements and drives three stepper
    motors.

The rover is mounted on top of the motion platform. The platform
provides simulated platform motion; it is a separate control subsystem
from the rover's propulsion system.

## System architecture

``` mermaid
flowchart TB
    subgraph Rover["Rover propulsion and navigation"]
        GCS["Ground Control Station<br/>Mission Planner"]
        FC["Pixhawk<br/>ArduRover"]
        UNO["Arduino Uno R4<br/>PWM input and conversion"]
        ESC["Left and right BLDC controllers"]
        MOT["BLDC wheel motors"]
        GCS <-->|Telemetry / configuration| FC
        FC -->|PWM outputs<br/>SERVO1_FUNCTION=73<br/>SERVO3_FUNCTION=74| UNO
        UNO -->|Motor command interface<br/>confirm exact signal wiring| ESC
        ESC --> MOT
    end

    subgraph Platform["Motion platform control"]
        COMP["Windows PC / Python pymavlink"]
        PIX["Pixhawk MAVLink interface"]
        LEVEL["Logic-level conversion<br/>verify voltage and direction"]
        ARD["Platform Arduino<br/>MAVLink + inverse kinematics"]
        DRV["Three stepper drivers"]
        STEPS["Actuators A, B and C"]
        COMP <-->|MAVLink / serial link<br/>connection configuration| PIX
        PIX <-->|TELEM2 serial link| LEVEL
        LEVEL <-->|UART| ARD
        ARD --> DRV --> STEPS
    end

    STEPS -.->|Supports rover mechanically| MOT
```

The diagram is a functional overview, not a pin-to-pin wiring schematic.
Confirm the actual Pixhawk port, logic-level converter wiring, Arduino
pins, driver terminals, grounds and power connections against your
hardware before energizing the system.

## Repository layout

``` text
.
├── README.md
├── .gitignore
├── Rover/
│   ├── Speed_input_test_oct28/
│   ├── PWM_conversion_test/
│   ├── Pixhawk_PWM_test/
│   └── Pixhawk_to_Controller_PWM/
├── Motion_Platform/
│   ├── Arduino/
│   └── Pymavlink/
├── Documentation/
│   ├── Rover_Setup.md
│   ├── Motion_Platform_Setup.md
│   └── System_Architecture.md
└── Media/
    ├── Wiring_Diagrams/
    └── Project_Photos/
```

Folder names may be adjusted to match the actual files in the
repository.

## Hardware overview

### Rover

-   Pixhawk flight controller running ArduRover
-   Arduino Uno R4 PWM interface
-   Two BLDC motor controllers
-   Two BLDC wheel motors
-   Battery and power distribution
-   Ground Control Station (Mission Planner)

### Motion platform

-   Pixhawk MAVLink interface
-   Arduino platform controller
-   Logic-level converter for the serial interface, where required by
    the actual hardware voltage levels
-   Three stepper motors and their stepper drivers
-   Windows PC running Python and `pymavlink`

## Rover setup

See [Documentation/Rover_Setup.md](Documentation/Rover_Setup.md) for the
PWM configuration and staged test procedure.

The documented ArduPilot output assignments are:

  Parameter             Value Function
  ------------------- ------- ----------------
  `SERVO1_FUNCTION`      `73` Throttle Left
  `SERVO3_FUNCTION`      `74` Throttle Right

Consult the [ArduPilot Rover motor and servo configuration
guide](https://ardupilot.org/rover/docs/rover-motor-and-servo-configuration.html)
when configuring or changing outputs.

### Pixhawk-to-controller PWM reverse control

The rover's reversible PWM control path uses a Pixhawk output connected
to the Arduino motor-control interface. The configured neutral command
is **1500 µs**. For a direction change, the intended command sequence is
to return the PWM command to neutral before requesting the opposite
direction. This supports both RC-driven operation and pre-defined
ArduRover missions.

The Arduino-side implementation is intended to manage commands without
blocking the main loop. Where Hall-sensor feedback is implemented and
wired, it can be used to confirm that the motor has stopped before
allowing the opposite direction. A neutral PWM command alone does not
prove that the motor has physically stopped.

The two reverse-control sketches are:

| Sketch | Purpose |
|---|---|
| `Pixhawk_to_Controller_PWM_Reverse.ino` | Pixhawk PWM input and reversible motor-command handling |
| `Reverse_test.ino` | Standalone test of the reverse-command sequence |

Place these files in `Rover/Pixhawk_to_Controller_PWM/` in the
repository. Confirm the PWM input pin, neutral/deadband thresholds,
Hall-sensor wiring and stop-confirmation logic against the actual sketch
and hardware before powered testing.

## Motion platform setup

See
[Documentation/Motion_Platform_Setup.md](Documentation/Motion_Platform_Setup.md).

Known firmware details from the current implementation:

  Item                                     Value
  ---------------------------------------- ------------------------
  Arduino MAVLink system ID                `42`
  Arduino MAVLink component ID             `191`
  Pixhawk target system/component          `1 / 1`
  Platform command                         `31010`
  Home command                             `31011`
  Status command                           `31012`
  Emergency-stop command                   `31013`
  USB serial in the supplied Python test   `COM11`, `115200 baud`
  Arduino TELEM2 serial                    `57600 baud`
  Step pins A / B / C                      `9 / 7 / 5`
  Direction pins A / B / C                 `8 / 6 / 4`

Check the source code and hardware revision before using these values
with a different build.

## MATLAB mathematical modelling

The motion-platform subsystem includes a MATLAB model for the three
controlled platform degrees of freedom:

- Roll
- Pitch
- Heave

The model implements inverse kinematics for the three-actuator mechanism,
individual-axis tests, combined-motion trajectory generation and
numerical feasibility checks.

See [MATLAB 3-DOF Model](Motion_Platform/MATLAB_3DOF_Model/README.md)
for the mathematical formulation, assumptions, MATLAB source files,
validation results and current limitations.

**Model status:** The inverse-kinematics tests have demonstrated
numerical feasibility for the tested trajectories. The geometry and
actuator parameters are currently illustrative and require measurement
and hardware verification. Forward kinematics remains preliminary.

## Safety

-   Secure the rover and raise the driven wheels for initial propulsion
    tests.
-   Keep people clear of moving wheels, linkages and platform actuators.
-   Verify battery voltage, polarity, common ground and logic-level
    compatibility before connecting electronics.
-   Test one subsystem at a time before integrated operation.
-   Keep a physical emergency power-disconnect accessible.
-   The current firmware's `AccelStepper.stop()` behavior is a
    controlled deceleration request, **not** an immediate power cut. Do
    not treat the software ESTOP command as a safety-rated
    emergency-stop circuit.
-   The current platform HOME routine is software zeroing unless a
    physical homing sensor is installed and used. Do not assume it
    detects a mechanical reference.

## Software

-   ArduPilot / ArduRover
-   Mission Planner
-   Arduino IDE and required Arduino libraries
-   Python 3
-   `pymavlink`

Install pymavlink in the Python environment used for the platform
scripts:

``` powershell
python -m pip install pymavlink
```

## Documentation and diagrams

-   [Rover setup](Documentation/Rover_Setup.md)
-   [Motion platform setup](Documentation/Motion_Platform_Setup.md)
-   [System architecture](Documentation/System_Architecture.md)

Add verified photographs and detailed pin-to-pin wiring drawings under
`Media/`. Link them from the relevant documentation pages.

## Contribution and maintenance

Keep source files, wiring diagrams and documentation synchronized. When
changing a pin, parameter, command ID, baud rate or hardware component,
update the relevant documentation in the same commit.

## License

No license has been selected yet. Until a license is added, do not
assume others have permission to reuse, modify or redistribute this
project's code or documentation.
