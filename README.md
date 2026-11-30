## Building

I built this project with VS Code with the PlatformIO extension.

The platform is pinned to espressif32 6.3.2 (ESP-IDF 5.0.2) and it has to be pinned as this is the latest version that the LoRaWAN library supports.

1. Clone with:

       git clone --recursive https://github.com/Orangeturtles2/gps-tracker

2. Create `include/api_keys.h` (I did not include mine here):

       #pragma once
       #define TTN_DEV_EUI "0000000000000000"
       #define TTN_APP_EUI "0000000000000000"
       #define TTN_APP_KEY "00000000000000000000000000000000"

   For the sake of compliation, the code compiles with placeholder values..

3. Build and upload with PlatformIO or:

       pio run -t upload

Notes:
- The project path cannot contain spaces
- Close the serial monitor before uploading, it doesn't automatically reset the board, so press RST after opening it to see the boot log.
