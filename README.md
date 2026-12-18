# Camera Stream

A desktop receiver for camera video and GPS telemetry from CameraTelemetrySensor, with motor command controls.

## Build

Dependencies: CMake 3.20+ and Qt 6 (Core, Network, Quick, Qml, Quick Controls 2).

```sh
cmake -S . -B build
cmake --build build -j
```

## Run

```sh
./build/ReceiverApp/CameraStream
```

Run CameraTelemetrySensor on the camera computer with this computer's IPv4 address as its receiver. In this app, select **Start receiving**. Allow UDP ports `5004` and `5005` through the receiving computer's firewall.

The right panel displays GPS telemetry received on UDP `5005`. The motor buttons send ASCII UDP datagrams to the CameraTelemetrySensor computer on port `5006`: Left sends `L,500`, Right sends `R,500`, and Stop sends `0,0`. Enter the CameraTelemetrySensor computer's IPv4 address in the motor panel.

CameraTelemetrySensor currently handles these text commands in its software simulator only. It logs simulated left/right/stop commands when `motor_simulation_enabled` is true; it does not drive physical motors.

Receiver bind address and ports can be set in `config/camera.json` or by passing another JSON file with `--config path/to/file.json`.

## Video transport

Camera frames are JPEG encoded, split into bounded UDP packets, reassembled, and shown in the application window. UDP may drop frames on a congested or unreliable network.
