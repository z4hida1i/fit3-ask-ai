# Ask AI for Galaxy Fit3

Ask AI is a free, open-source **AI assistant for the Samsung Galaxy Fit3** (Galaxy Fit 3, SM-R390). Type, swipe or handwrite a question on the band, and read the answer on the band. Your Android phone asks the AI in the background, so it can stay in your pocket.

It is a community app: the band must already run the unofficial app hub from fit3-toolkit or a compatible firmware. It does not work on a stock Galaxy Fit3.

![Ask AI on the band: start page, swipe keyboard, handwriting, a delivered question and its answer](docs/band.png)

*Drawn by the band app's own code in the PC simulator, with stand-in fonts.*

## What it does

- **Three ways to write:** tap the keys, swipe over them, or draw letters with a finger.
- **Word suggestions and auto-correct**, with common Roman Urdu words too. It remembers words you use.
- **Learns your handwriting** with *Teach my letters*.
- **Follow up** on an answer, or ask for a shorter or longer one.
- **Ready questions:** up to eight you can ask with one tap.
- **Shows where your question is:** sending, delivered, waiting. It tries again by itself and says so if it fails.
- **Keeps your last 20 answers** on the band, to read without the phone.

## Download

Get both files from [Releases](https://github.com/z4hida1i/fit3-ask-ai/releases/latest): `Fit3-Ask-x.y.apk` for the phone and `AskAI-x.y.f3x` for the band.

## You need

- A Galaxy Fit3 (SM-R390) on firmware **R390XXU0AZA3** that already runs the app hub from [fit3-toolkit](https://github.com/yksen/fit3-toolkit) or a compatible firmware such as [Fit3-Workbench](https://github.com/gustavollps/Fit3-Workbench). Ask AI does not flash anything itself.
- A phone with Android 10 or newer, connected to the band with Galaxy Wearable.
- A free [OpenRouter](https://openrouter.ai) account, or a free Gemini key from Google.

## Install

1. Install the APK on the phone and open **Ask AI**.
2. Tap **Connect** and sign in to OpenRouter. There is no key to copy. If you prefer Gemini, tap *Use a key instead*.
3. Allow **Nearby devices** and **Notifications**.
4. In Galaxy Wearable, open the band's notification settings and turn on **Ask AI**.
5. Put `AskAI-x.y.f3x` on the band:
   - **Fit 3 Companion:** *Band > Band apps > Add custom app from a .f3x*. Type the version from the file name.
   - **fit3-toolkit phone app:** the *Apps* tab.
6. Close Companion, open **Ask AI** on the band and ask something.

<img src="docs/phone.png" width="260" alt="Ask AI on the phone: connect a free AI, allow access to the band, let the band see the app">

The first time, the phone also sends a dictionary of about 0.9 MB to the band. Keep the two close for a minute or so.

**To update,** install the new files over the old ones. Your AI connection and settings stay.

## If no answer comes

| The band says | Do this |
|---|---|
| *The Ask AI notification is missing* | Open Ask AI on the phone, then tap *Notification for the band* in its settings |
| *The band is not connected to the phone* | Check Bluetooth and Galaxy Wearable |
| *Not delivered yet* | Wait: it tries again after 30 and 60 seconds. Close other apps that use the band's files, such as Fit 3 Companion |
| *The phone got your question, but no answer came back* | Look under *From your band* in the phone app: it shows the reason |

If it happens often, set the battery use of Ask AI on the phone to *Unrestricted*.

## Questions

**Can the Galaxy Fit3 run an AI assistant?** Not as sold. With an app hub such as fit3-toolkit's and this app, yes. The AI itself runs online, not on the band.

**Is this ChatGPT?** No. It uses the free models that OpenRouter offers at the moment, or Google Gemini with your own key. You can pick the model on the phone.

**Is it really free?** The app is free and only names free models. OpenRouter limits free use, currently to about 50 questions a day for an account without credit.

**Does it work without the phone?** No, the phone must be near and online. Earlier answers can be read without it.

**Can I speak my question?** No. The app has no voice input.

**Which languages?** The band shows plain Latin letters only. The keyboard knows English and common Roman Urdu words. The AI can answer in other languages written in Latin letters, without accents.

**Does it know today's weather or news?** No. The AI cannot look things up online.

**Does it drain the battery?** The phone app works only when the band sends something; it does not check in the background. Battery use has not been measured.

## Privacy

Your questions go to the AI service you connect, and free services may keep them and learn from them, so leave out anything private. There are no ads, no tracking and no server of ours. Details: [PRIVACY.md](PRIVACY.md).

## Status and limits

- 1.6 works on one real Fit3 (R390XXU0AZA3) with one Android phone. Most checks run in a PC simulator and an Android emulator.
- This is unofficial software running without a sandbox on modified firmware. Use it at your own risk.
- AI answers can be wrong. Do not rely on them for health, safety or money.
- A question can have 300 letters.

Reports and ideas are welcome in [Issues](https://github.com/z4hida1i/fit3-ask-ai/issues).

## How it works

The band saves the question in a small file and sends a short signal as a reply to the phone app's notification, through Galaxy Wearable. The phone reads the file over Bluetooth, leaves a receipt, asks the AI and writes the answer back. The handwriting is read on the band by a small neural network (4-bit weights), so nothing you draw leaves it.

## Build and test

Needs Python 3 with Pillow, a JDK, Node.js, and the Android SDK with build-tools 36.0.0, platform 36 and an NDK. Only tried on Windows.

```
python tools/build_band.py     # build/AskAI.f3x
python tools/build_phone.py    # build/Fit3-Ask.apk, signed with your own new key
python tools/test.py           # both apps against a simulated band
```

Want to help? See [CONTRIBUTING.md](CONTRIBUTING.md).

## More for the Galaxy Fit3

[Fit3 Reader](https://github.com/z4hida1i/fit3-reader): read PDFs, books and documents on the band.

## Credits

Built on [fit3-toolkit](https://github.com/yksen/fit3-toolkit) by yksen and ideas from [Fit3-Workbench](https://github.com/gustavollps/Fit3-Workbench). Word list from the Android Open Source Project. Handwriting learned from UJI Pen Characters 2 (CC BY 4.0).

Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Not affiliated with or endorsed by Samsung, Google or OpenRouter.
