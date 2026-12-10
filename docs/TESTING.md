# Testing Report

This report separates what has **actually been tested** from what is **still pending**. Nothing below is claimed as passed unless it was really run.

**Environment constraint:** the development PC (Windows 11) has no usable C++ compiler, and by project rules none may be installed (no MSYS2/MinGW/local Emscripten). Windows security settings must not be changed. The C++ code is therefore compiled and tested for the first time by **GitHub Actions** after the repository is pushed.

---

## 1. Tests performed (development session, 10 Dec 2026)

### 1.1 Physics and AI simulation (logic mirror)

A step-by-step simulation re-implementing the exact formulas of `src/pong.cpp` was run with Node.js: constants, `PredictBallX`, `BallTouchesPaddle`, `BounceOffPaddle`, the sub-stepped `UpdateBall`, and `UpdateAIPaddle`. Each run played 1 200 matches (2 simulated human players × 3 difficulties × 200 matches), and several tuning runs were made. Every 7th frame was a 1/30 s lag spike.

| Check | Result |
|---|---|
| Ball never leaves the side walls | **Passed** (0 violations) |
| AI paddle never moves faster than its speed limit (no teleport) | **Passed** (0 violations) |
| After a paddle hit, the vertical speed is always ≥ 50 % of total speed (no horizontal-only movement) | **Passed** (minimum ratio exactly 0.500) |
| Difficulty ordering Easy < Medium < Hard | **Passed**, see table |
| Hard is beatable | **Passed**: the "good" simulated player wins 31 % of matches against Hard |

Simulated results with the final difficulty values (match win rate of the *simulated human*):

| Simulated player | Easy | Medium | Hard |
|---|---|---|---|
| Casual (0.30 s reaction, ±30 px error) | 99 % | 87 % | 0 % (wins ~22 % of points) |
| Good (0.22 s reaction, ±20 px error, aims shots) | 100 % | 100 % | 31 % |

*Note (later change):* these match rates were simulated with **first to 5**. The match length was later changed to **first to 3**. The AI and physics did not change, so the chance of winning each *point* is the same. Shorter matches give the weaker side a better chance. For example, a player who wins 22 % of points wins about 7 % of first-to-3 matches (calculated: p³(1 + 3q + 6q²) with p = 0.22, q = 0.78), compared with almost 0 % in first-to-5. The simulation was not re-run.

**Bug found and fixed by this simulation:** the first difficulty values made Hard practically unbeatable (simulated humans won 0 %), with Medium too easy. Hard's speed went from 420 to 370, its reaction time from 0.14 to 0.18 s, and its error from 14 to 20 px. Medium and Easy were adjusted slightly.

*Limitation:* this is a JavaScript copy of the formulas, not the compiled C++. The same checks are repeated on the real C++ by `tests/selftest.cpp` in GitHub Actions (section 2).

### 1.2 Web page (`web/shell.html`) in a real browser

The page was served from a local test server under a **sub-folder path** (`/missing/` and `/stub/`) and opened in the Chromium-based browser built into Claude's development app. A small stub script stood in for the compiled game.

| Check | Result |
|---|---|
| Game files missing (404) → readable error message + Reload button | **Passed**: "Could not download the game files (index.js)…" |
| Loading progress bar driven by Emscripten-style status messages | **Passed** |
| Overlay hides when the runtime reports it is ready | **Passed** |
| Canvas gets keyboard focus after loading | **Passed** (`document.activeElement` = canvas) |
| Arrow keys and Space do not scroll the page (`defaultPrevented` = true, `scrollY` = 0) | **Passed** |
| Canvas keeps a 3:4 ratio and fits a 1024×768 viewport (shown at 558×744) | **Passed** |
| Wide screen (1440×860): side panels with controls / AI info appear | **Passed** (visual check) |
| Relative `index.js` path works under a sub-folder (GitHub Pages subpath) | **Passed** |

### 1.3 Static checks

| Check | Result |
|---|---|
| `bash -n build-web.sh` (shell syntax) | **Passed** |
| Every Raylib function used exists in Raylib 6.2's `raylib.h` with the same signature (checked against the official header for tag 6.2) | **Passed** (manual review) |
| Raylib web build command and GLFW flag taken from Raylib 6.2's official `src/Makefile` / `examples/Makefile` | Done |
| Emscripten 5.0.3 = version used by Raylib 6.2's own WebAssembly CI | Verified from Raylib's workflow file |
| GitHub Actions versions exist and run on Node 24 (`checkout@v6`, `cache@v5`, `setup-emsdk@v16`, `upload-pages-artifact@v5`, `deploy-pages@v5`) | Verified from each action's published `action.yml` |
| Careful manual code review of `pong.cpp` | Done. Found and fixed 3 bugs (below) |

### 1.4 Bugs discovered and fixed during development

| # | Bug | Fix |
|---|---|---|
| 1 | AI movement divided by `paddleSpeed * dt`. On a frame with `dt = 0` (possible on the very first frame) that is 0/0, which would put the paddle at NaN | Replaced with `ClampValue(distance, -maxStep, maxStep)`. No division |
| 2 | The end-screen score text was created with `TextFormat` before the HUD made more `TextFormat` calls. Raylib reuses a small ring of buffers, so the text could be overwritten | Call `TextFormat` right where the text is drawn |
| 3 | In the playing state, pause input was read *after* updating the match. Pressing P on the exact frame the match ended could pause a finished match and later resume past the winning score | Read pause/restart input first; update the match only if neither was pressed |
| 4 | `StartMatch()` initialised audio, which would crash the headless Node.js self-test | Audio now starts from user input in `UpdateFrame()` (also a better match for browser autoplay rules) |
| 5 | Difficulty balance: Hard unbeatable (see 1.1) | Retuned values |

---

## 2. Automated tests that run in GitHub Actions (pending first run)

`tests/selftest.cpp` includes the real `src/pong.cpp`, is compiled with Emscripten and runs with Node.js before the game is built. **Any failed check stops the build, so nothing is deployed.**

| Group | Checks |
|---|---|
| AI prediction | straight-line prediction exact (366.67), ball moving away handled, 300 random multi-bounce shots match a double-precision step simulation within 1 px, Hard predicts a bank shot correctly, Easy misjudges it by > 50 px |
| Paddle reflection | centre hit → straight, edge hit → 60°, ball pushed outside the paddle, speed never above maximum |
| Rally invariants | 360 AI-vs-AI points across all difficulties, at normal and maximum (1.5×) speed, with lag-spike frames: no wall escapes, no horizontal-only movement, AI never exceeds its speed limit (also prints points won/lost per difficulty) |
| Match flow | new match starts 0–0, serve waits for the countdown, first serve goes to the human, 3 AI points → defeat, restart resets scores, the side that conceded receives the serve, 3 human points → victory |
| Speed ramp | new match at normal speed, no speed-up before 12 s of play, +8 % after 12 s, ball already in flight speeds up immediately, stops at 1.5×, faster serves at higher levels, speed cap still holds, restart and menu reset the speed |

**First cloud run (10 Dec 2026, run #1):**
- Raylib 6.2 built for the web, with one harmless warning inside Raylib's bundled `stb_vorbis.c`.
- `tests/selftest.cpp` compiled and ran: **19 checks run, 0 failed**. The difficulty statistics it printed (AI vs the Medium demo AI, 60 points each) were Easy 3 won / 57 lost, Medium 31 / 29, Hard 54 / 5, which confirms the intended Easy < Medium < Hard ordering on the real C++.
- `src/pong.cpp` compiled to WebAssembly.
- The run then **failed in the last file check**. Emscripten minifies `index.html` and removes attribute quotes (`src=index.js`), and the check only accepted `src="index.js"`. **Fixed** to accept both forms. Deployment is pending the next run.

---

## 3. Testing checklist (still to do after deployment)

Mark each item when you test it in Chrome, Edge and Firefox.

### Compilation and deployment
- [ ] GitHub Actions build job is green (Raylib built, self-test passed, game compiled)
- [ ] Deploy job is green, and the page opens at https://hamza-x82ik.github.io/pong-claude-code/
- [ ] No red errors in the browser console (`F12`) while loading and playing

### Gameplay
- [ ] A/D and arrow keys move the paddle smoothly; it stops at both walls
- [ ] Ball bounces off both side walls
- [ ] Centre hits go straight, edge hits go sharply sideways
- [ ] Ball gets faster during a rally
- [ ] Scoring works for both sides, the countdown shows 3-2-1, and the ball resets to the centre
- [ ] Victory screen at 5–x, defeat screen at x–5, final score correct
- [ ] P pauses / resumes, R restarts (score back to 0–0), Esc pauses then returns to the menu
- [ ] 1/2/3 change difficulty in the menu and on the end screens; the HUD shows the chosen level
- [ ] Mouse clicks work on all buttons
- [ ] M mutes sound; sound plays after the first key press / click
- [ ] On a phone: sound plays from the first tap, with no delay, during a long rally

### AI
- [ ] Easy: slow, reacts late, is often fooled by wall bank shots
- [ ] Medium: handles single bank shots, makes occasional mistakes
- [ ] Hard: fast and accurate, angles returns away from you, but can be beaten
- [ ] AI paddle moves smoothly (no shaking) and never jumps instantly

### Stability
- [ ] Very long rally (ball at max speed): no ball passing through paddles
- [ ] Hitting the ball with the paddle's very corner: no sticking or double bounce
- [ ] Pressing R repeatedly, and playing several matches in a row
- [ ] Pausing just before the ball reaches a paddle, then resuming
- [ ] Switching tabs during play → game is paused on return
- [ ] Resizing the browser window: canvas rescales, game continues

## 4. Known limitations

- C++ compilation, the C++ self-test and deployment are **unverified until the first GitHub Actions run**.
- The game has not yet been *played by a person* in its compiled form.
- Difficulty balance was tuned against simulated players, not real players.
- Touch controls were checked in a phone-sized browser window; testing on a range of real phones is still recommended.
- Fixed 600×800 resolution scaled by CSS (slightly soft on high-DPI screens).
- Automated browser (end-to-end) tests are not included. They would need extra tooling (e.g. Playwright) in CI, which was judged unnecessary complexity for this assignment.
