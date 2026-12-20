# Privacy

Ask AI has no server of its own, no ads, no analytics and no tracking.

## What leaves your phone

| To | What | When |
|---|---|---|
| OpenRouter, or Google if you added a Gemini key | Your question, up to four earlier questions and answers when you follow up, short instructions for the AI, and the phone's date and time | When you ask something |
| openrouter.ai | A request for the public list of free models | At most twice a day, only when OpenRouter is connected |
| openrouter.ai | The sign-in, in your own browser | When you tap *Connect* |

OpenRouter passes the question to the company that runs the chosen model. **Free services may keep your questions and learn from them.** Read [OpenRouter's](https://openrouter.ai/privacy) and [Google's](https://ai.google.dev/gemini-api/terms) terms, and leave out anything private. If both are connected, a question that OpenRouter cannot answer may go to Gemini.

## What stays on the phone

- Your OpenRouter or Gemini key, in the app's private storage, not encrypted by the app. It is left out of Android backups.
- Your last 20 questions and answers. *Forget these* in the app removes them.

## What stays on the band

- Your last 20 answers with their questions, the words you use often and your handwriting samples. Nothing is encrypted, so anyone holding the band can read them.
- fit3-toolkit's usual firmware lets anyone in Bluetooth range connect to the band and read its files. See its [guide](https://github.com/yksen/fit3-toolkit/blob/HEAD/docs/howto.md).

## Permissions of the phone app

- **Nearby devices (Bluetooth):** to read the question from the band and write the answer.
- **Notifications:** the band replies to the app's notification to send its signal. The app does not read your other notifications.
- **Internet:** to ask the AI.
- **Start after a restart:** to show that notification again.
- **Foreground service, wake lock:** to finish an answer while the phone sleeps.

To end the connection, disconnect in the app and delete the key *Ask AI for Fit3* on OpenRouter's website.
