# asteroid-perigram

An unofficial Telegram client for [AsteroidOS](https://asteroidos.org) watches, made for reading and
short answers. It uses the Telegram API and needs no phone nearby.

| Chats | Messages | Answers |
|---|---|---|
| ![List of chats](docs/chats.png) | ![A group with a photo](docs/chat.png) | ![Ready answers](docs/reply.png) |

- sign-in with a QR code on the watch
- private chats and groups, with photos
- ready answers, or a keyboard
- replies to a chosen message
- English and Polish

There are no channels, secret chats or calls, and no notifications while the app is closed.

## Requirements

- AsteroidOS with Qt 6, on a watch with a network connection.
- For writing, [asteroid-glide](https://github.com/NoszonyLab/asteroid-glide). The handwriting of AsteroidOS
  has no recognizer in Qt 6; ready answers work without a keyboard.
- About 35 MB of free space, and 50 MB of memory while it runs, of which 28 MB are private.

## Install

Build the packages as described below and install them on the watch:

```sh
opkg install libtdjson*.ipk libqrencode4_*.ipk perigramd_*.ipk asteroid-perigram_*.ipk
```

## Sign in

1. Open **Perigram** on the watch.
2. In Telegram on the phone, open **Settings**, **Devices**, **Link Desktop Device**.
3. Tap the watch and scan the code.

## Use

Open a chat and tap the arrow at the bottom to answer. Hold a message to reply to it. A written message is
sent by the paper plane, after the keyboard is closed.

To sign out, hold the last row of the chat list, or end the session in Telegram on the phone.

## How it works

`perigramd` runs [TDLib](https://core.telegram.org/tdlib), Telegram's own library. The app talks to it
over D-Bus, which starts it on demand. It exits a minute and a half after the app is closed, once
everything is sent. Opened chats are marked as read and the account is shown as online, as in any other
client.

Messages and the sign-in are kept in `~/.local/share/perigram`, readable by the user of the watch only
and not encrypted.

## Build

Get an `api_id` and an `api_hash` at [my.telegram.org](https://my.telegram.org/apps) and put them into
`local.conf`:

```
TELEGRAM_API_ID = "<api_id>"
TELEGRAM_API_HASH = "<api_hash>"
```

Add `layer/` to `bblayers.conf` of an AsteroidOS build and run:

```sh
bitbake asteroid-perigram
```

The recipes build the last commit on `main`. The packages are in `tmp/deploy/ipk/`.

To run the tests of the daemon:

```sh
cmake -S daemon -B build -DPERIGRAM_DAEMON=OFF -DPERIGRAM_TESTS=ON
cmake --build build && ctest --test-dir build
```

## License

GPL-3.0-or-later, see [`LICENSE.md`](LICENSE.md). Not affiliated with Telegram.
