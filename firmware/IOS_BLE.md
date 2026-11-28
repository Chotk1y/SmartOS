# SmartOS CYD — iOS / Xcode CoreBluetooth

Advertise name: **SmartOS-CYD**

| Role | UUID |
|------|------|
| Service | `A1B20001-C0DE-4F00-9A11-534D4152544F` |
| RX (write) | `A1B20002-C0DE-4F00-9A11-534D4152544F` |
| TX (notify) | `A1B20003-C0DE-4F00-9A11-534D4152544F` |
| INFO (read) | `A1B20004-C0DE-4F00-9A11-534D4152544F` |

## Writes (phone → device)

- Plain UTF-8 text → message bubble on the CYD
- `CMD:PLAY` `CMD:PAUSE` `CMD:NEXT` `CMD:PREV` `CMD:HOME` `CMD:STATUS`
- `CMD:BRIGHT:180`
- `WIFI:YourSSID|YourPassword`
- `WIFI:CLEAR`

## Notifies (device → phone)

- `ACK:...` `MSG:...` `STATUS:{...}` `EVT:WIFI_OK` `EVT:BLE_CONNECTED`

Enable notifications on TX after connecting. INFO returns a small JSON status blob.
