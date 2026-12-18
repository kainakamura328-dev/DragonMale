# Local STT and semantic translation test

1. Install the Sherpa-ONNX C API runtime and the two selected language models.
2. Enter Cloudflare Account ID and an API token with Workers AI permission for text translation.
3. Select the user's language and partner's language.
4. Start microphone and PC loopback capture.
5. Confirm that partial captions update locally on each independent track.
6. Speak a short incomplete phrase: it should remain provisional and should not trigger a translation request.
7. Complete the clause or pause at a complete thought: only that committed text should be translated.
8. Confirm each committed phrase appears once under the matching track.
9. Disconnect the network: local captions should continue, while online translation reports a network error.
10. Confirm no audio is uploaded to Cloudflare.
