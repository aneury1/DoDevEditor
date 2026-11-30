# Alpha 13 — AI Assistant request diagnostics

When sending a chat message, the plugin opens **Output → AI Assistant — Request Output** and selects that tab. The same tab is reused per request. It can be opened from the Workspace button **Request Output** or **Tools → AI request output**.

The lower read-only field displays the actual prepared UTF-8 JSON request body, including model (if set), system prompt, the bounded conversation history, current user message, generation parameters and `stream: false`. The exact same serialized string is passed to `CURLOPT_POSTFIELDS` with its byte length; the body is not reconstructed independently for the UI. A prepared body may be visible even when a missing credential, invalid model, cancellation or transport failure prevents upload.

The upper read-only field displays the provider, POST endpoint (query/fragment hidden), model, current transport stage, elapsed milliseconds, request size, actual libcurl uploaded/downloaded byte counters and final HTTP status/error. While waiting, the UI refreshes approximately twice per second. It is not a token-generation progress bar: non-streaming providers do not expose that progress. For early failures HTTP status may be unavailable. Model discovery is unchanged.

No Authorization header or session/environment API key is added to the diagnostics. The payload itself is intentionally unredacted and can contain sensitive prompts or prior assistant replies. Do not copy/share it indiscriminately. Only the most recent prepared request is retained in memory, not persisted by the plugin. Clear request output when idle; changing provider, starting a new conversation or switching workspaces clears it as well. Closing the Output tab does not cancel the job and does not reopen it in the background. Reopening restores the latest trace. Cancel from the Workspace to request cooperative cancellation.

## SDK and host

No ABI struct changes. `job.poll` is a new optional event, delivered on the host thread only to the owner of a non-discarded pending job, with the view ID as its decimal string payload, at most every 500ms per job. It is intended for observing shared thread-safe progress snapshots, not for launching additional jobs. Workers must not call Context or touch GUI objects. Existing plugins that do not subscribe are unaffected. A plugin using the event on an older host will still get its final completion callback but not live progress ticks.

The generic GUI updates read-only text controls in place when no other view structure or values change. Explicit commands that open/reuse Output views now select those views. The user can switch away while a request runs; periodic updates do not explicitly activate the diagnostics.

## Build and verification

Rebuild both the host and plugins:

```sh
./build.sh --jobs 8 --build-dir build-alpha13
```

Windows: `./build.ps1 -Jobs 8 -BuildDir build-alpha13`.

The local HTTP fixture checks the exact displayed body against received bytes, delayed progress, view reuse/closure/reopening, provider separation, authentication omission, successful and HTTP-error status, cancellation, and absence of persisted conversation/credential data. Native wxWidgets rendering, Windows execution and live commercial provider calls are not covered by the headless tests.
