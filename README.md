# Grumpy Screen for Klipper

Grumpyscreen is a fork of GuppyScreen specifically for Simple AF, OpenCentauri Cosmos and Others

## Features

:white_check_mark: Setup Wifi  
:white_check_mark: Print Status  
:white_check_mark: Extrude/Retract  
:white_check_mark: Temperature Control  
:white_check_mark: Fans/LED/Move Control  
:white_check_mark: Print Fine Tune (Speed, Flow, Baby Stepping, Pressure Advance)  
:white_check_mark: Start a Print from Usb or Reprint  
:white_check_mark: Exclude Object  
:white_check_mark: Console Logging  
:white_check_mark: Spoolman Integration  
:white_check_mark: MMU support (AFC, Happy Hare)

## Print tiles

Hold a file tile for about 0.4 seconds to open its Print/Delete dialog. This
applies to both Printer and USB files; scrolling does not open the dialog.
Large libraries create only a few rows of tiles initially, reusing them as you
scroll. Previews load for visible files and stay cached while the panel is open.

## Wi-Fi networks

Tap a saved network to connect, or hold it for about 0.4 seconds to open the
Forget confirmation. For a new network, hold its row to open the password
dialog; a short tap does nothing. Scrolling does not activate either action.
Opening Network or refreshing clears the previous Wi-Fi results while a new
scan runs.

Wi-Fi scans time out after 15 seconds and show an error with a Retry button.
Set `wifi_scan_timeout_sec` under `[ui]` in `grumpyscreen.cfg` (or your override
file) to change the wait in whole seconds. Missing, non-positive or invalid
values use the 15-second default.
Ethernet status updates independently and remains visible when Wi-Fi scans fail.

## Support ZIP builds

The support ZIP action shows "No USB drive detected" when its script exits
with code `2`. Downstream builds can choose a different code with
`SUPPORT_ZIP_NO_USB_EXIT_CODE`, for example:

```sh
./build.sh rpi SUPPORT_ZIP_NO_USB_EXIT_CODE=7
```

The same variable works with `make`, which passes it to the compiler as
`-DSUPPORT_ZIP_NO_USB_EXIT_CODE=7`. Use a clean build directory when changing
this option. Exit code `0` always indicates success; other codes show the
generic failure message unless they match the configured no-USB code.

## Credits

- [Guppyscreen](https://github.com/ballaswag/guppyscreen)
- [OpenKE](https://github.com/coreflake1/guppyscreen)
- [Material Design Icons](https://pictogrammers.com/library/mdi/)
- [Material Design WebFont](https://github.com/Templarian/MaterialDesign-Webfont)
- [Moonraker](https://github.com/Arksine/moonraker)  
- [KlipperScreen](https://github.com/KlipperScreen/KlipperScreen)  
- [Fluidd](https://github.com/fluidd-core/fluidd)  
