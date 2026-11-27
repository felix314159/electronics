# Wired Mouse to Bluetooth Mouse (Zowie FK1+)

![Final Result](./final.png)

What happened to the USB breakout you ask? I ripped the USB part off the first time I tried to insert a mouse (`D-` track ripped off (but not fully) along with it). This is the resoldered + hotglued fixed, you could say improved version of this breakout.

## Parts

* Wired mouse Zowie FK1+ (why did they only make a wireless version of the smaller FK1?)
* Pico 2 W
* USB-A 2.0 female breakout
* 2x 27 Ohm resistor

## Wiring

### USB Breakout

* `VCC` -> breadboard `+` rail
* `GND` -> breadboard `-` rail
* `D+` -> `27 ohm res` -> Pico `GP0`
* `D-` -> `27 ohm res` -> Pico `GP1`

### Pico 2 W

* `VBUS` (Pin 40) -> breadboard `+` rail
* `GND` (e.g. Pin 38) -> breadboard `-` rail

### Powering the Pico

* The point of this project is that your mouse becomes 'wireless' so just power the breadboard `+` rail with whatever portable 5V supply you have.

## Compiling to flashable uf2 format

The entire firmware is in [zowie_mouse.c](./zowie_mouse.c). With an Arm embedded GCC toolchain, CMake 3.24+, Ninja and Pico SDK 2.2.0 with its submodules installed, run the following from this folder, and remember to set `PICO_SDK_PATH` to your SDK checkout first. The first configure downloads the pinned PIO USB driver and stack headers from the [upstream bridge](https://github.com/shiomachisoft/pico_usb_ble_hid_bridge/tree/222a89ff8462f551b6d7ba8f809a8ebc9aaf7836).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

If this works, you should end up with `zowie_mouse.uf2`.

## Result

I tested it on Linux Mint and Windows 11, the mouse works perfectly well, you just pair it via bluetooth (it advertises as 'ZOWIE FK1+ BLE'). There even is a simpler alternative design where you don't need a USB breakout at all: Just use a female USB-A to male micro USB adapter so directly connect the mouse to the pico, if you do that you don't even need the two resistors (but you do need a slightly different firmware). I decided to go with the breakout because I do not own the adapter in question. Most of the heavy lifting was done by a [previous project](https://github.com/shiomachisoft/pico_usb_ble_hid_bridge), and modifying our C file to work for a different mouse should be simple nowadays. If you care about competitive gaming (e.g. retaining the 1000 hz polling feeling without any delay at all for very fast movements), you probably do not want to go with the pico we used here. Instead you should buy the Seeed XIAO BLE nRF52840 MCU as sender and the [NRF52840 dongle](https://www.digikey.de/en/products/detail/nordic-semiconductor-asa/NRF52840-DONGLE/9491124) for the receiving device, this would give you ultra-low latency (basically low power bluetooth with proprietary nordic timings). Maybe I will do this a follow-up project in the future ;)