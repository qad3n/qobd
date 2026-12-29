# qobd

Reads the VIN and live engine RPM from a car through an ELM327 USB adapter, in the terminal. Linux only. It is a proof of concept, tested on one vehicle.

## Build and run

Needs cmake and a C compiler.

```sh
./build
./qobd
```

The adapter has to be `/dev/ttyUSB0`. If opening it fails, your user probably lacks access to serial ports. On Arch, join the `uucp` group and log in again:

```sh
sudo usermod -aG uucp $USER
```
