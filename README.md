# RasterBox

## A fun but powerful bare metal x86_64 retro arcade system

## Why did I do this
### **Because I can.**

In all seriousness, I made it because retro arcade emulators and games are fun to mess around with and play but so is bare metal programing so I combined both of them

## Project structure
The bootloader is a 2 stage bootloader and is located in the `boot` directory

The kernel contains all of the logic and menus for launching and playing games as well as managing the system and is located in the `kernel` directory

The sdk alows anyone to make their own games
and is meant to be simple to use while still being powerful with advanced users and is located in the `sdk` directory

The `tools` directory contains various tools to ease developement of games
and the operating system

## Building

I have no plans or willpower to somehow get this to build on Windows so use option 2

#### Option 1
On any Unix/POSIX-like system (Linux, macOS, BSD), run the following command with GNU make to build the OS image and launch it in QEMU: `make run`

#### Option 2
For any other platforms that cannot build from source, pre built releases are provided that can be loaded directly into QEMU on any supported operating system.