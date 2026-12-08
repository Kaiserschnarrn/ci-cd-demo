# Live demo runbook

Everything here was verified on the Mac in `Präsi/` with the board on
`/dev/cu.usbserial-140` (CH340 clone, VID:PID `1A86:7523`).

## 0. What already works

| Check | Command | Result |
|-------|---------|--------|
| Host tests | `pio test -e native` | 6/6 pass, < 1 s |
| Uno build | `pio run -e uno` | Flash 15.0 %, RAM 18.9 % |
| Flash board | `pio run -e uno -t upload` | 4,840 bytes written |
| HIL smoke test | `python scripts/hil_test.py` | `HIL PASS` |

The board resets when the serial port is opened, so the boot banner appears
reliably. Keep the Arduino Serial Monitor closed while the HIL script runs —
only one program can own the port.

## 1. Put the repository on GitHub

The local repository is already initialised, committed and has `origin` set to
`git@github.com:Kaiserschnarrn/ci-cd-demo.git` (SSH authentication works). You
only need to create the remote:

1. Open <https://github.com/new>.
2. Name: `ci-cd-demo`.
3. **Public** is easiest for a demo. Do **not** add a README, .gitignore or
   license — the local repo already has them.
4. Create the repository, then push:

```bash
cd "Präsi/ci-cd-demo"
git push -u origin main
```

The push triggers the pipeline. Open **Actions → CI** and watch
`Unit tests`, `Build uno`, `Build nano`, `Static analysis` and `CI OK`.

> With the GitHub CLI (`brew install gh`, `gh auth login`) the repository
> creation is one command: `gh repo create ci-cd-demo --public --source=. --remote=origin --push`.

## 2. Register the Mac as a self-hosted runner

GitHub-hosted runners have no USB, so the HIL job must run here.

1. Repository → **Settings → Actions → Runners → New self-hosted runner**.
2. Choose **macOS** and the architecture from `uname -m`
   (`arm64` on Apple Silicon, `x64` on Intel).
3. Run the commands GitHub shows **in `~/actions-runner`**. Do not install the
   runner inside `Präsi/`: the workspace path then contains
   `Elements of Professional Embedded Software Development`, and the runner's
   shell cannot handle the spaces (`/bin/bash: .../Elements: No such file`).
   Use `arduino` as an extra label:

   ```bash
   mkdir -p ~/actions-runner && cd ~/actions-runner
   # ... download + extract the runner as shown by GitHub ...
   ./config.sh --url https://github.com/Kaiserschnarrn/ci-cd-demo --token <TOKEN> --labels arduino
   ```

4. Start it in the foreground and leave the terminal open:

   ```bash
   cd ~/actions-runner
   caffeinate -dimsu ./run.sh
   ```

   `caffeinate` prevents the Mac from sleeping during the demo.
5. The runner must show **Idle** under Settings → Actions → Runners, with the
   labels `self-hosted`, `macOS`, `ARM64`/`X64` and `arduino`.

The runner runs as your user, so it can access `/dev/cu.usbserial-140`. No
`sudo` or serial-group setup is needed on macOS.

## 3. Trigger the HIL job (the live part)

1. **Actions → CI → Run workflow**.
2. Branch: `main`.
3. Tick **Run the hardware-in-the-loop test on the self-hosted runner**
   (it is pre-checked).
4. **Run workflow**.

What the audience sees:

- `Build uno` / `Build nano` on GitHub-hosted runners.
- `HIL test (self-hosted, Arduino)` waiting, then picking up the Mac runner.
- `pio device list` printing `/dev/cu.usbserial-140`.
- `pio run -e uno -t upload` flashing the board.
- `hil_test.py`: `BOOT`, `PING → PONG`, `MODE SOLID`, `MODE OFF`, `HIL PASS`.
- The on-board LED changing between blinking, solid and off.

### Make the flash visible

A flash of the *same* firmware is invisible: the board already runs it, so the
LED behaves exactly as before. Before the HIL run, put the board into a
different state so the audience can see the change:

1. Put the board into a different state, e.g. LED off:

   ```bash
   cd "Präsi/ci-cd-demo"
   .venv/bin/python scripts/set_mode.py OFF
   ```

2. Start the HIL workflow.
3. The job flashes the board and ends with `MODE BLINK` — the LED starts
   blinking.

Or run the HIL job on a tag instead of `main` (select the tag in the
**Run workflow** dropdown). The HIL job stamps the tag into `src/fw_version.h`,
so the log shows `BOOT version=v1.1.0` and the test asserts that version. That
is stronger evidence than the LED alone.

Quick local check that the board really runs the firmware:

```bash
cd ~/actions-runner/_work/ci-cd-demo/ci-cd-demo
. .venv-runner/bin/activate
python scripts/hil_test.py
```

## 4. Trigger the release job

After the first green run, push a tag:

```bash
git tag v1.0.0
git push origin v1.0.0
```

**Releases** then contains `blinkops-v1.0.0.hex`, `.elf` and `SHA256SUMS`.
The release job does **not** flash the board; it publishes the artifact. To
flash the tagged version, run the HIL job on the tag (see above).

For the live part, pre-create `v1.0.0` and push a fresh `v1.1.0` during the
talk:

```bash
git tag v1.1.0
git push origin v1.1.0
```

That gives you a second, visibly new Release without changing any code.

## 5. Pre-flight checklist (do this tonight or 30 minutes before)

- [ ] Push `main` once and confirm all jobs are green.
- [ ] Run the HIL job once so the runner workspace and PlatformIO cache are warm.
- [ ] Push `v1.0.0` once and confirm the Release exists; keep `v1.1.0` for the
      live demo.
- [ ] Runner terminal is open, runner shows **Idle**.
- [ ] `caffeinate` is active; laptop is on power.
- [ ] Arduino Serial Monitor / any serial terminal is closed.
- [ ] Board is plugged in, LED is blinking, D2 jumper/button is attached.
- [ ] GitHub is logged in in the browser; Actions tab is open.
- [ ] Fallback ready in a second terminal:

      ```bash
      cd "Präsi/ci-cd-demo"
      ./scripts/demo_local.sh
      ```

- [ ] Optional: record a screen capture of a successful HIL run as the last
      resort.

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| HIL job stays queued | Runner is offline, or the `arduino` label is missing. |
| `No Arduino-like serial port found` | Close the Serial Monitor; check `pio device list`. |
| `Permission denied` on `/dev/cu.*` | Run the runner as your user, not as a service under another account. |
| `pio: command not found` | The workflow adds `/opt/homebrew/bin` and uses a venv; re-run the job. |
| `/bin/bash: .../Elements: No such file or directory` | The runner lives in a path with spaces. Move it to `~/actions-runner` (see above). |
| `externally-managed-environment` from pip | The workflow uses `.venv-runner`; do not install into Homebrew Python. |
| Board does not reset / no `BOOT` line | Replug the board; CH340 clones sometimes need a second open. |
| Runner cannot check out | Make sure the repo is public, or configure credentials for the runner. |
