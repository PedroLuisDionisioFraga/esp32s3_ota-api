# Platform OTA example

Demonstrates **authenticated platform-style** firmware delivery: a single HTTPS GET
with `ota_api_config_t::disable_auto_redirect`, the same path the SBC-WXXX OTA
service uses. Redirects are rejected, `Content-Length` must be positive before the
OTA slot is touched, and a present `Content-Type` must be
`application/octet-stream` (see ota-api **0.3.12+**).

## Quick start

1. Build and flash this example (`idf.py build flash monitor`).
2. On the host, from `examples/platform`:

   ```bash
   python ../common/ota_server.py --platform-response good
   ```

3. Copy the printed URL into **menuconfig → Example Configuration → default
   firmware upgrade url endpoint** (or pass it on the console).
4. On the device serial console:

   ```text
   plat> ota
   ```

With `hello_world.bin`, success requires an image that is not identical to the
running application header; use a firmware you built for this project when
exercising a full successful update.

## Lab: header refusals (0.3.12)

Restart `ota_server.py` with each mode, then run `ota` again:

| `--platform-response` | Device result |
| --------------------- | ------------- |
| `good` | `ESP_OK` when the image is accepted |
| `chunked` | `ESP_ERR_INVALID_RESPONSE` (chunked / no positive CL) |
| `text_plain` | `ESP_ERR_INVALID_RESPONSE` (wrong Content-Type) |
| `no_type` | `ESP_OK` with **Content-Type header absent; continuing** in the log |
| `zero_length` | `ESP_ERR_INVALID_RESPONSE` |

Type `lab` on the console for the same table.

## Optional HTTP Basic

Set **HTTP Basic username/password** in menuconfig. The credentials are sent on
the first request (`CONFIG_ESP_HTTP_CLIENT_ENABLE_BASIC_AUTH` is on in
`sdkconfig.defaults`). The stock `ota_server.py` does not require Basic auth; use
it when testing against your own platform mock.

## Related reading

- Root [README.md](../../README.md) — *Authenticated download in a single request*
- [examples/common](../common) — shared `ota_server.py` and certificates