# PONG: Human vs Machine

A vertical, neon-styled Pong game written in **C++** with **Raylib**, compiled to **WebAssembly** with **Emscripten**, built in the cloud by **GitHub Actions**, and hosted on **GitHub Pages**. No installation is needed to play: it runs in a normal web browser.

You control the cyan paddle at the bottom. The red paddle at the top is a **rule-based, predictive AI**. It works out where the ball will arrive, including bounces off the side walls, and moves there within a speed limit.

> Programming Fundamentals lab project, BS Artificial Intelligence (Semester 1), NUTECH Islamabad.

**Expected playable URL (once deployed):** https://hamza-x82ik.github.io/pong-claude-code/
This address only works after the steps in [Deployment](#deployment-github-pages) succeed. See [Testing status](#testing-status).

---

## Features

| Area | What is implemented |
|---|---|
| Gameplay | Frame-rate independent paddle movement, ball physics with sub-steps (no tunnelling), angle depends on where the ball hits the paddle, speed increases every hit (capped), the whole game speeds up the longer a match lasts (+8 % every 12 s of play, up to 1.5×), first to 3 wins, 3-2-1 serve countdown |
| AI | Predicts the arrival point with wall reflections, reaction delay, stable per-shot error, occasional misjudgements, defensive positioning, and on Hard it deliberately angles returns away from you |
| Difficulty | Easy, Medium, Hard. Changes speed, reaction time, prediction depth, accuracy and tactics |
| Screens | Animated main menu (AI-vs-AI demo rally in the background), gameplay HUD, pause, victory, defeat, fade transitions |
| Visual effects | Ball trail (array), glowing paddles and ball, impact sparks, score bursts, screen shake, confetti on victory, dot grid that lights up near the ball |
| Audio | Optional procedural chip-tune sound effects (generated with sine/square waves, no audio files). Starts only after a key press, click or tap, as browsers require. Desktop build: Raylib audio. Browser build: the same tones played with the Web Audio API from `web/shell.html`, for instant, stutter-free sound on phones. `M` mutes |
| Browser | Auto-pauses on tab switch or focus loss, page never scrolls with arrow keys, canvas scales to the window, loading bar and readable error messages |
| Assets | None. Everything is drawn procedurally with Raylib, so there are no fonts, images or sounds to download |

## Controls

| Key | Action |
|---|---|
| `A` / `←` | Move left (in menu: previous difficulty) |
| `D` / `→` | Move right (in menu: next difficulty) |
| `Enter` (or `Space` in menu) | Start / confirm / resume / replay |
| `1` `2` `3` | Easy / Medium / Hard (menu, victory and defeat screens) |
| `P` | Pause / resume |
| `R` | Restart the match |
| `Esc` | During play: pause. On pause / end screens: return to the main menu |
| `M` | Mute / unmute sound |
| Mouse | Menu, pause and end-screen buttons are clickable |
| Touch (phone / tablet) | Drag a finger left / right anywhere on the field and the paddle follows it instantly; tap the buttons; tap **II** (top bar) to pause |

## Difficulty levels

| Setting | Easy | Medium | Hard |
|---|---|---|---|
| AI paddle speed (px/s) | 270 | 330 | 370 (the human gets 520; all speeds grow with the speed ramp) |
| Reaction delay | 0.40 s | 0.24 s | 0.18 s |
| Wall bounces it can foresee | 0 | 2 | 6 |
| Random aim error (per shot) | ±40 px | ±26 px | ±20 px |
| Chance of a big misjudgement | 25 % | 12 % | 8 % |
| Aims returns away from you | No | No | Yes |

The AI's error is chosen **once per shot**, so its paddle moves smoothly instead of jittering. Hard is challenging but beatable. Long rallies make the ball faster than its paddle can comfortably handle, and wide-angle shots from your paddle's edge are its weakness. Full explanation: [docs/AI-ALGORITHM.md](docs/AI-ALGORITHM.md).

## Technology stack

| Part | Choice | Version (pinned) |
|---|---|---|
| Language | C++17 (procedural style, single file `src/pong.cpp`) | – |
| Graphics / input / audio | [Raylib](https://www.raylib.com/) | **6.2** (git tag) |
| Compiler to WebAssembly | [Emscripten SDK](https://emscripten.org/) | **5.0.3** (the version Raylib 6.2's own CI uses) |
| Cloud build | GitHub Actions (`ubuntu-24.04` runner) | – |
| Hosting | GitHub Pages (deployed from Actions) | – |

HTML/CSS/JS is used only for the page around the canvas (`web/shell.html`). All game logic, physics and AI are in C++.

## Repository structure

```
pong-claude-code/
├── src/pong.cpp               ← the whole game (C++)
├── tests/selftest.cpp         ← automated physics/AI tests (run in CI with Node.js)
├── web/shell.html             ← web page around the game canvas (loading/errors/focus)
├── build-web.sh               ← builds Raylib, runs tests, compiles the game to dist/
├── .github/workflows/deploy.yml  ← GitHub Actions: build + deploy to Pages
├── docs/
│   ├── AI-ALGORITHM.md        ← how the AI works, with worked examples
│   ├── PF-CONCEPTS.md         ← Programming Fundamentals concepts, with code
│   ├── VIVA-GUIDE.md          ← project explanation + viva questions & answers
│   └── TESTING.md             ← what was tested and what is still pending
├── README.md
├── .gitignore / .gitattributes
```

CMake is not used. A short shell script (`build-web.sh`) is easier to read and is all the build needs.

## How the build works (GitHub Actions)

On every push to `main` (or when you click **Run workflow**), `.github/workflows/deploy.yml`:

1. Checks out the repository on a free GitHub-hosted Linux machine.
2. Installs **Emscripten 5.0.3** (`emscripten-core/setup-emsdk`, cached between runs).
3. Restores the compiled Raylib library from cache if it exists.
4. Runs `build-web.sh`, which:
   - clones **Raylib 6.2** and builds `libraylib.web.a` with Raylib's official command `make PLATFORM=PLATFORM_WEB`
   - compiles `tests/selftest.cpp` and runs it with Node.js. **If any check fails, the build stops and nothing is deployed.**
   - compiles `src/pong.cpp` into `dist/index.html`, `dist/index.js` and `dist/index.wasm`
   - checks those files exist and that the page uses relative paths only
5. Uploads `dist/` as a Pages artifact and deploys it to GitHub Pages.

Pull requests only build and test. They are not deployed.

## Deployment (GitHub Pages)

You only need to do this once.

**1. Create the repository**: on GitHub, create a new **public** repository named `pong-claude-code` (do not add a README, .gitignore or licence, because this folder already has them).

**2. Push this folder** (from PowerShell, inside `Pong-Claude-Code`):

```powershell
git remote add origin https://github.com/hamza-x82ik/pong-claude-code.git
git push -u origin main
```

(The local repository and first commit are already prepared. If `git push` asks you to sign in, use the browser login window. Never paste a password or token into a file.)

**3. Turn on Pages from Actions**: in the repository, open **Settings → Pages**. Under **Build and deployment → Source**, choose **GitHub Actions**. Nothing else needs changing.

**4. Run the build**: open the **Actions** tab. If the workflow did not start automatically after the push (it can fail before step 3 is done), click **Build and Deploy (WebAssembly) → Run workflow → Run workflow**.

**5. Watch progress**: click the running workflow. *Compile C++ to WebAssembly* takes roughly 3–6 minutes the first time (Emscripten + Raylib are downloaded and compiled) and is faster later thanks to caching. Then *Deploy to GitHub Pages* runs.

**6. Play**: when both jobs show a green tick, the deploy job shows the link. It should be https://hamza-x82ik.github.io/pong-claude-code/

## Building yourself (optional)

You do **not** need a local compiler. Everything happens in GitHub Actions. On a Linux/macOS machine that already has an activated Emscripten SDK, the same build is:

```bash
bash build-web.sh          # output in dist/
python3 -m http.server -d dist 8080   # then open http://localhost:8080
```

`src/pong.cpp` also compiles as a normal desktop Raylib program (it uses `#if defined(__EMSCRIPTEN__)` to choose the browser main loop or a desktop `while` loop), but the browser build is the main deliverable.

## Troubleshooting

| Problem | What to do |
|---|---|
| Workflow fails at **Deploy** with "Pages not enabled" / 404 | Do step 3 (Settings → Pages → Source: GitHub Actions), then **Re-run all jobs** |
| Workflow fails in **Build Raylib, run logic tests, compile game** | Open that step's log. Errors show the file and line. A line starting `FAIL:` comes from the self-test. Copy the red error text and report it (see below) |
| `deploy` job waits for approval / environment error | Settings → Environments → `github-pages`: make sure `main` is allowed to deploy |
| The page shows "Could not download the game files" | Wait a minute after the first deploy and hard-refresh (`Ctrl+F5`) |
| The page stays on "Loading…" | Check the browser console (`F12`). Make sure you opened the `https://…github.io/pong-claude-code/` address, not the raw file |
| Keys do nothing | Click on the game once to give it keyboard focus |
| No sound | Sound starts after your first key press / click / tap. Check that `M` (mute) is off and the tab isn't muted. On an iPhone, also check the volume and, on older iOS versions, the ringer (silent) switch |
| Game paused by itself | It auto-pauses when you switch tabs or click outside the game. Press `P` or `Enter` |

**Reporting a cloud-build failure:** copy the first red error block from the Actions log (plus ~10 lines above it) and share it, e.g. with Claude Code. Most failures are a compiler error with a file/line number, a failed self-test line (`FAIL: …`), or a Pages setting.

## Known limitations

- On touch screens the paddle follows the finger almost instantly (up to 2400 px/s), which is faster than the keyboard (520 px/s). This was chosen so the paddle feels attached to the finger. Touch was tested in a phone-sized browser window with simulated touches, not on many real phones.
- The canvas has a fixed 600×800 resolution scaled by CSS, so it can look slightly soft on very high-DPI screens.
- The default Raylib pixel font is used on purpose (no external font files).
- The AI is rule-based (prediction + tuned imperfections). It does **not** use machine learning or neural networks.
- Difficulty balance was tuned against simulated players, not a large group of real players.

## Testing status

Summary (details in [docs/TESTING.md](docs/TESTING.md)):

- **Done locally:** the browser page was tested in a real browser (loading bar, error message for missing files, canvas scaling, keyboard focus, arrow/space keys not scrolling the page, relative paths under a sub-folder). The physics and AI maths were checked with a step-by-step simulation (no wall escapes, no AI speed violations, ball never stuck moving sideways). Difficulty values were calibrated with it. The build script passed a shell syntax check.
- **Pending (runs on first push):** compiling the C++ with Emscripten, the automated `tests/selftest.cpp` checks, and deployment to GitHub Pages. No C++ compiler was available on the development PC (by design, see the project constraints), so **the C++ code has not been compiled yet** and the game has not yet been played in its final WebAssembly form.

## Licence and credits

Game code: written for this course project. Raylib is © Ramon Santamaria, zlib/libpng licence. Emscripten is MIT/University of Illinois licensed. No third-party art, fonts or sounds are included.
