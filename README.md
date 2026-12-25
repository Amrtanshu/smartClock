# smartClock

## Chloe C++ migration

This branch contains the starter scaffold for Chloe's C++17 and Qt Quick 5 application. The C++ executable opens an empty QML window while the services, models, and screens are being developed.

With a C++17 compiler, CMake 3.16 or later, and the Qt 5.15 Quick development and QML runtime modules installed:

```sh
cmake -S . -B build
cmake --build build
./build/chloe
```

## Legacy Python/Kivy app

The previous app and its assets are archived in [v1/](v1/). The legacy code and service assume the original checkout layout, so running the archived app requires adjusting those paths.
