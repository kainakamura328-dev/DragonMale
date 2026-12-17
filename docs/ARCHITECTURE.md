# Architecture

- Cloud Orchestrator: dispatches and monitors specialist services; not in the real-time audio hot path.
- Local Runtime Manager: owns queues, cancellation, resource limits, and safe fallback behavior.
- STT / Translation / TTS: provider-agnostic interfaces.
- Audio Engine: capture/playback abstraction.
- Platform adapters: Telegram, Windows UI Automation, browser extension, virtual audio.

The UI currently exposes settings and status only. Provider implementations are intentionally not stubbed as successful.
