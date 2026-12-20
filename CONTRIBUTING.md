# Contributing

Reports from other bands and phones help most: this app was tried on one Galaxy Fit3 and one phone.

## Reporting a problem

Use the issue form. Say which versions you have, what you did, what the band showed, and the line under *From your band* in the phone app. **Remove your AI key and private questions first.**

## Changing the code

- Keep pull requests small, and say what you tested and where: simulator, emulator or a real band.
- Run `python tools/test.py`. Add a check for what you changed.
- The band app has no globals, no libc and at most 32,768 bytes when loaded; `tools/build_band.py` refuses more. Write files rarely and in small pieces: big writes restarted bands.
- A new phone app must work with an older band app, and the other way round.
- Only free models may be used without the user choosing otherwise.

## Not accepted

- Firmware, or anything else of Samsung's.
- Code or data without a license that allows it. Add new sources to `NOTICE`.
- Keys, tracking or ads.

By opening a pull request you agree that your contribution is under [Apache-2.0](LICENSE). Please be kind to each other.
