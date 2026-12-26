# AUX climate control with Loxone

Each ESPHome node exposes one climate entity over local HTTP. Loxone reads its
state and mirrors changes from the physical remote into a native AC Control block.
The command path stays blocked while the block is synchronizing.

## Configure one unit

1. Import VI_AC.xml and VO_AC.xml into Loxone Config as virtual HTTP input and
   virtual output templates. Replace 192.0.2.10 and ac-example throughout with
   the node address and climate object ID. Use a stable address. Allow HTTP
   only from trusted clients. The ESPHome API encryption key does not protect HTTP.
2. Check the climate URL with GET. Expect quoted current_temperature,
   target_temperature, mode, fan_mode and swing_mode fields. Set polling to
   10 seconds, a 2000 ms timeout and one allowed timeout. VI_Outdoor.xml
   optionally reads the numeric outdoor sensor once per minute.
3. Create one AC Control block and one Code16 block per unit. Replace all three
   AC_BLOCK_UUID placeholders in ac-sync.c with the local AC Control UUID and
   paste the program into Code16. Keep command outputs disconnected for the
   first feedback check.
4. Recreate the State blocks using state-tables.xml as a reference. This file
   lists ordered StateText rows for manual wiring. Only the VI and VO files
   are import templates. Preserve row order, including empty fallback rows.

## Wiring

| State | Inputs in order |
| --- | --- |
| feedback-mode | First mode byte, fifth mode byte, HTTP online |
| feedback-fan | First fan byte, HTTP online |
| feedback-swing | First swing byte, HTTP online |
| native-mode, native-fan, native-swing | Corresponding feedback result |
| native-temperature | Target temperature from HTTP, HTTP online |
| desired-mode | AC mode, AC status |
| desired-fan, desired-swing | AC fan or air direction respectively |

Connect Code16 AI1 through AI6 to native-mode, native-fan, native-swing,
native-temperature, feedback-mode and desired-mode in that order. The raw
mode index is 0 for offline, then 1 through 6 for OFF, HEAT_COOL, COOL,
HEAT, FAN_ONLY and DRY. The fifth byte distinguishes HEAT_COOL from HEAT.

Wire the first two inputs of the four HTTP State blocks as follows.

| State | I1 | I2 |
| --- | --- | --- |
| http-mode | Code16 AQ3 | Code16 AQ2 pulse |
| http-temperature | AC target | Delayed mismatch against HTTP target |
| http-fan | desired-fan | Delayed mismatch against feedback-fan |
| http-swing | desired-swing | Delayed mismatch against feedback-swing |

Use a separate NotEqual and 0.3 s OnDelay for each mismatch. Connect I3 to
feedback-mode, I4 to Code16 AQ1 and I5 to a window-open signal on all four
blocks. Also connect window-open to the AC off input. Use zero for a closed
window. The mode table can still issue OFF when the window opens.

Route each HTTP State text output to its matching analog virtual output.
The POST commands use URL parameters and a small form body. The temperature
table formats 16–32 °C to one decimal place. Verify that offline feedback
blocks commands, that a remote change produces no echo, and that restoring
feedback while the unit is off leaves it off before enabling normal use.

## ESPHome example

The example uses ESPHome 2025.12.5 and the component in this checkout.
Copy the examples/loxone directory and components directory into a private
build directory, keeping the relative paths. Provide wifi_ssid, wifi_password,
api_encryption_key and ota_password in a local secrets.yaml beside ac-example.yaml.
Run `esphome compile ac-example.yaml` there. Check the ESP-12E board and UART
pin assignments against your hardware. Serial logging is disabled on this bus.

Reserve an address for the node in DHCP. With api.reboot_timeout set to 0s,
the node can serve Loxone over HTTP without a persistent native API client.
Wi-Fi recovery retains its separate 15-minute timeout. A new node needs a
unique name and matching climate name and URLs. Keep secrets and compiled
images private.
