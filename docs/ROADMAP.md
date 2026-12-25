<!--
SPDX-FileCopyrightText: 2026 The Voice Notes authors (sequr.be)
SPDX-License-Identifier: GPL-3.0-or-later
-->

# Roadmap

Voice Notes records voice notes hands-free (while driving, for example), transcribes them offline on the device and
exports them as Markdown. This page says what exists, what is next, and the design rules that decisions are measured
against. Build and release instructions are in [BUILDING.md](BUILDING.md) and [RELEASING.md](RELEASING.md).

## Design rules

- **Private by default.** No analytics, no accounts, no cloud. The only network use is downloading a speech model (and the small speech-check model)
  when the user asks for it (HTTPS, pinned revision, SHA-256 checked). Only `ModelDownloader.kt` may use network APIs, and the
  build fails otherwise. Models can also be imported from a file, so the app works with network access revoked.
- **No Google services.** Built for GrapheneOS and plain AOSP; no Play Services, no tracker libraries (checked by the
  build).
- **Never lose a note.** Audio is saved before transcription; a failed transcription keeps the audio.
- **Extensible.** Triggers and transcription engines are separate extension points.
- **Reproducible and verifiable.** Pinned toolchain and dependencies; a clean local build and the CI build of every release (v0.1.0 to v0.7.0)
  are byte-identical, and F-Droid's own build of v0.6.0 and v0.7.0 matches the signed release.

## Done

- Recording from a Quick Settings tile, an in-app button, a home-screen widget, a headset or steering-wheel button, and
  an Android Auto media entry (record only; other audio pauses while recording). Bluetooth microphone when connected.
- Offline transcription with whisper.cpp (beam search, short-note speed-up), language auto-detection among the user's
  preferred languages, a speech check (Silero VAD) that skips silent recordings, re-transcription with kept versions.
- Model management: download with checksum, import, delete; one recommended model and a smaller fallback.
- Battery-aware transcription (pauses below 15 %, resumes at 25 % or on charger, none in battery saver, manual always
  allowed); optional automatic removal of old recordings.
- Share and export: share sheet, Markdown export, append to a user-chosen file.
- Labels and one search bar (words search the text, `label:name` the labels only; version 0.3.0).
- Target SDK 36 (Android 16): the toolchain moved to Android Gradle Plugin 8.9.3 and Gradle 8.11.1, and recording, the headset-button service, 
  model downloads, background transcription jobs and back navigation were checked on a phone (version 0.5.0).
- Sorting: newest or oldest first, remembered, with a header for each day (version 0.4.0).
- Backup and restore (version 0.2.0): one file, optionally encrypted, merge or replace, checked before and after ([BACKUP.md](BACKUP.md)).
- Release readiness: GPL-3.0-or-later with REUSE metadata, pinned toolchain script, dependency verification, a check
  script (licences, lint, tests, privacy guards), run-time CPU variant selection, shrunk release build, store texts.

## Next, in order

1. **Publishing, remaining part.** Versions 0.1.0 to 0.7.0 are released (Tangled, GitHub mirror, Obtainium). F-Droid answered the
   questions ([fdroid/questions-to-fdroid.md](fdroid/questions-to-fdroid.md)): open a Request For Packaging, with everything built
   from source or downloaded by the user. The one bundled binary (the speech-check model) is now downloaded like the Whisper models.
   The policy asks for three months of active development, which the project reaches on 2027-01-23; until then the request waits
   (readiness checklist and request text: [fdroid/rfp-draft.md](fdroid/rfp-draft.md)). The other conditions are met: recording from
   Android Auto is validated in a real car, and F-Droid's own tools (`lint`, `readmeta`, `checkupdates`, `build`) pass on the recipe.
2. **Automated model benchmarking** (design and progress: [BENCHMARK.md](BENCHMARK.md); the decision rule is written down before any result; 
   steps 1 and 2 of 5 are done). A repeatable harness that compares new speech models (Whisper family first, engine
   and model kept swappable) on word error rate, hallucinations, language identification, speed and memory, using only
   generated or openly licensed speech. Recordings of the maintainers' own voices are never uploaded or published.
3. **In-car validation, remaining part** (it needs the real car). Android Auto on a real head unit is validated (2026-10-29 to 2026-11-02, fixes in
   0.6.0 and 0.7.0): in the test car the head unit takes the audio back right after the hands-free link opens, so notes carry on with the
   phone's microphone, and since 0.7.0 the app learns that for a device and starts with the phone's microphone at once. Still open:
   the headset button alongside a music app, speech-check tuning and accuracy with road noise, and a guard against repetition loops in transcripts.
4. **Colour themes (for fun, last): released in 0.7.0.** Extra schemes next to the system light and dark theme and dynamic
   colour: Paper, high contrast, "Matrix" and "Dracula". Chosen under *Appearance* in the menu, with the default staying
   "follow the system". Tried on a phone on 2026-10-28 (all themes on the main screens, large font, one theme in landscape).
   A later idea of **low priority**: a **Custom** theme where you enter your own HEX colours (see [THEMES.md](THEMES.md)).
   Design and the measured contrast of each palette: [THEMES.md](THEMES.md). The set: Light, Dark, Paper, High contrast (follows the system), 
   Matrix, Dracula.
5. **Accrescent** (an app store for GrapheneOS and other privacy-minded phones). Checked on 2026-11-03 against Accrescent's published
   [app requirements](https://accrescent.app/docs/guide/appendix/requirements/): release 0.7.0 meets every automated and manual check
   (signed with a release key, signature scheme v2, 64-bit native code only, target SDK 36, not debuggable, no self-updater, no
   accessibility, VPN or input-method service; `RECORD_AUDIO` is on their list of permissions that get a manual review). What is left:
   (1) **a developer account:** the console takes only allowlisted GitHub logins and was not accepting new requests at the time, so ask
   again later; (2) **a bundletool copy of each release:** Accrescent wants an APK set built with Google's `bundletool`, not our single
   APK, so the release workflow needs a step that builds an app bundle and an APK set signed with the same key (same certificate
   fingerprint as the APK, to be checked) and attaches it to the release; (3) **domain verification:** the app ID `be.sequr.voicenotes`
   belongs to `sequr.be`, so a TXT record `_accverify.sequr.be` with the code they email; (4) the store listing and the 512 x 512 icon
   (the icon exists); (5) probably an upload to their console for every release (not confirmed). Their list is not exhaustive and can
   change, so read it again when the account exists.
6. **A documentation site at `voicenotes.sequr.be`.** A small, static site for people who do not read a repository: what the app
   does, how to install it (Obtainium, F-Droid and Accrescent once they exist, by hand), how to check the signature, privacy, the
   Android Auto and Bluetooth notes, backup, and the build instructions. Hosting to decide between Tangled's own static sites (if it
   offers them) and GitHub Pages from the mirror; either way the pages come from files in this repository (the existing `docs/`, `README.md`
   and `PRIVACY.md` stay the single source) and are built by a workflow, with a DNS record for the subdomain. Rules: no analytics, no
   cookies, no third-party fonts, scripts or embeds (it must keep the privacy promise too); screenshots show invented notes only; the
   page that states the signing fingerprint must stay in step with `README.md`.

## Code health

Items from a critical review of the codebase (2026-12-25). These are technical debt and improvement opportunities,
not user-facing features. Priority order: correctness first, then testing, then architecture, then security, then performance.

### Correctness and safety

- **WAV memory loading.** `WhisperTranscriber.readSamples` loads the entire WAV file into memory as bytes, then converts
  to floats (~57 MB for a 10-minute note). Stream or memory-map instead.
- **Native error conflation.** `speech_seconds` in `whisper_core.cpp` returns `-1` (error) and `0` (no speech); the caller
  treats both as "no speech found." Use a distinct error sentinel or `std::optional<float>`.
- **Backup restore TOCTOU.** `BackupManager.restore` checks `activeCount()` before the transaction, leaving a race window.
  Move the check inside `db.runInTransaction`.
- **No boot receiver.** After reboot, WAITING notes and the headset-button service need the app opened once. Add a
  `BootReceiver` to reschedule jobs and restore services.

### Testing gaps

- **No tests for `TranscriptionRunner`.** Extract pure decision logic (status transitions, first-transcript detection)
  into a testable object.
- **`BatteryPolicy` edge cases untested.** Add tests for boundary conditions (exactly 15%, 25%, charging transitions).
- **`ModelStore` untested.** Add tests for `resolve`, `importFrom` (with synthetic files), `customId` naming.
- **`SearchQuery` edge cases.** Add tests for malformed queries, unicode, empty labels.

### Architecture and maintainability

- **`RecordingService` is a god object** (326 lines). Extract `AudioFocusManager`, `TranscriptionQueue`, and
  `NotificationBuilder`; keep the service as a thin coordinator.
- **`Settings` is a dumping ground** (127 lines). Split into `UserPreferences` and `TransientState` (`batteryLow`,
  `inflightNote`). Keep `Settings` as a facade.
- **Threading model unclear.** Multiple executors (`Io.executor`, `worker`) with no clear ownership. Document which
  thread does what at each executor declaration.
- **`NotesScreen` is 669 lines** with no tests. Extract sub-composables: `NoteCard`, `NoteDetails`, `SearchBar`,
  `RecordButton`.

### Security hardening

- **Redirect validation in `ModelDownloader`.** Host checking on redirects could be bypassed with crafted domains.
  Use strict host matching.
- **`verifyNetworkIsolation` can be bypassed.** String matching misses reflection-based network access. Consider a lint
  rule or additional checks for `Class.forName`, `Method.invoke`.
- **Backup salt is 16 bytes.** Acceptable but could be 32 bytes for a larger security margin.

### Performance

- **Model loaded on every transcription.** `WhisperTranscriber` is created fresh each time. Cache the instance and
  reload only when the model changes.
- **Partial download files can bloat.** `.part` files grow large if downloads are interrupted repeatedly. Add a retry
  limit or periodic cleanup.

## Known gaps

- The home-screen widget does not follow a colour theme chosen in the app (low priority; see [THEMES.md](THEMES.md)).
- Sorting is by time only. Other orders (by recording length, to clean up storage; by state, probably better as a
  filter) were left out; sorting by label is covered by `label:` search.
- No boot receiver: after a reboot, waiting notes and the headset-button service need the app opened once.
- Some transcripts start with "..."; the repetition guard does not exist yet.
- A note has one language. It is detected once, at the start, and the whole note is transcribed in it, so a note that switches
  language halfway (for example the second half in Dutch) gets that part translated or dropped. Per-segment language
  detection is an idea of **low priority**; the benchmark's mixed-language clips ([BENCHMARK.md](BENCHMARK.md)) will show how
  much it matters. Until then: one note per language.
- The app itself is in English only. Translating it is a **much later** item: today only 17 strings live in resource files, while
  roughly 160 texts are written directly into the screens, so it needs (1) a list of every string and moving them all into
  string resources, (2) a way to collect translations and keep them up to date, (3) a test that every language has every string
  (and that placeholders match), and (4) the store texts per language. It does not touch transcription, which already works
  in the language you speak.
- Search covers the current text of a note, not its older versions or the Markdown file it was appended to.
- Only tested on one phone model; CPU variants without i8mm/fp16/dotprod are verified to work but are slower.
- The widget and tile "add" buttons, voice start in Android Auto and the daily cleanup job's schedule are untested.
- Recording from Android Auto uses the phone's microphone in the one car it was tried in (the head unit takes the Bluetooth audio
  back about half a second after the link opens, and the radio resumes). How well a car's own microphone works, or whether another
  car holds on to it, is unknown; the app only learns, per device, to stop trying a microphone that does not hold.
