# Viva Guide: PONG: Human vs Machine

This guide helps you **understand** the project well enough to explain it in your own words. Read Part A first. Then try to answer the Part B questions yourself before reading the answers. Open `src/pong.cpp` next to this file.

---

## Part A: The project in 5 minutes

**What is it?** A vertical Pong game. You (cyan, bottom) play against the computer (red, top). First to 3 points wins.

**How does a game work?** Every game is a loop that runs about 60 times per second:

1. **Read input**: which keys are pressed?
2. **Update**: move the paddles and the ball, check collisions, update the score.
3. **Draw**: draw everything in its new position.

In our code, `UpdateDrawFrame()` is one turn of that loop: it calls `UpdateFrame()` (steps 1–2) and then `DrawFrame()` (step 3).

**Delta time (`dt`)**: the time since the last frame, about 0.016 s at 60 FPS. Moving by `speed * dt` makes the game run at the same speed on a slow or fast computer. We cap `dt` at 1/30 s, so one laggy frame can't make the ball jump too far.

**Ball physics.** The ball has a position and a velocity. Each frame: `position += velocity * dt`. When it hits a side wall, `vx` flips sign. When it hits a paddle, the new angle depends on where it hit: the centre sends it straight, the edge sends it at 60°. Each hit adds 22 px/s of speed, up to 860 px/s.

**Sub-steps.** At 860 px/s with dt = 1/30 s, the ball moves about 29 px in one frame, which is more than the paddle's 14 px thickness. It could jump straight over the paddle ("tunnelling"). So we split the movement into small steps of at most 4 px and check collisions after each one.

**The AI.** It calculates when the ball will reach its paddle (`time = distance / speed`) and where the ball will be then, simulating bounces off the side walls in a `while` loop. Then it moves there at a limited speed. Difficulty changes its speed, reaction time, how many bounces it can foresee, its accuracy and its tactics.

**The browser part.** Browsers can't run C++ directly. **Emscripten** compiles C++ into **WebAssembly** (`.wasm`), a fast binary format that all modern browsers run, plus a JavaScript "glue" file and an HTML page. **GitHub Actions** does this compilation on GitHub's computers, and **GitHub Pages** hosts the result as a website.

---

## Part B: Viva questions and answers

### Variables, constants and data types

**Q1. What is the difference between a variable and a constant? Give examples from your code.**
A variable's value can change while the program runs, for example `playerScore` goes up after every point. A constant is fixed, for example `const int WINNING_SCORE = 3;`. Constants put important numbers in one place with a meaningful name, and the compiler stops us from changing them by accident.

**Q2. Why are positions `float` and scores `int`?**
Positions and speeds need fractions. With `dt` ≈ 0.016 s, a paddle moves 520 × 0.016 = 8.32 px per frame, and an `int` would lose the 0.32 every frame. Scores are always whole numbers, so `int` is the right choice.

**Q3. What is an `enum` and why did you use one for the game state?**
An `enum` is a type with a fixed set of named values: `STATE_MENU, STATE_PLAYING, STATE_PAUSED, STATE_VICTORY, STATE_DEFEAT`. It's clearer and safer than using numbers like 0–4, because `gameState == STATE_PAUSED` explains itself.

**Q4. Why are most game variables global?**
In the browser, Emscripten calls `UpdateDrawFrame()` once per frame, and that function takes no parameters. Local variables would be destroyed at the end of each call, so data that must survive between frames (scores, ball, paddles) is stored globally. *Follow-up:* "Isn't that bad practice?" In large programs, yes. Here it's the standard, simplest pattern for Raylib + Emscripten, and every global is declared in one clearly commented section.

### Operators and conditions

**Q5. Explain `difficultyIndex = (difficultyIndex + 1) % DIFFICULTY_COUNT;`**
`%` gives the remainder. With 3 difficulties, 0→1, 1→2, and 2→(3 % 3)=0, so pressing right on Hard wraps around to Easy.

**Q6. Show a place where you use `&&`, `||` and `!`.**
`IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)`: either key moves left. `incoming && !brain.ballWasIncoming`: the ball is coming now AND was not coming last frame, which means a new shot just started.

**Q7. Where do you use if / else-if / else?**
In `HandlePointScored()`: if the player has 3 points (WINNING_SCORE) → victory; else if the computer has 3 → defeat; else → start the next serve countdown. `UpdateFrame()` also uses an else-if chain to run only the logic of the current screen.

### Loops

**Q8. Where do you use a `for` loop, and why there?**
When the number of repetitions is known: updating all 160 particles, shifting the 16 trail positions, drawing 3 difficulty buttons, and the physics sub-steps.

**Q9. Where do you use a `while` loop, and why not a `for` loop?**
In `PredictBallX()`. We don't know in advance how many times the ball will bounce before reaching the paddle, so the loop continues *while* there is time left. The desktop version of the game loop is also `while (!WindowShouldClose())`.

**Q10. Can the `while` loop in `PredictBallX` run forever?**
No. Each pass either finishes (sets `timeLeft = 0`) or counts one more bounce. Once `bounces` reaches `maxBounces`, the next pass must finish. If `vx` is 0 the loop condition is false straight away.

**Q11. Where are nested loops used?**
`DrawBackground()` draws a grid of dots: the outer loop goes over rows (y), the inner loop over columns (x). Each dot gets brighter when the ball is close (Pythagoras distance). `DrawGlowText()` uses a 3×3 nested loop to draw a faint copy of the text at each offset, which makes the glow.

### Functions

**Q12. Why split the program into functions?**
Each function has one job and a clear name, which makes the code easier to read, test and reuse. For example, `UpdateAIPaddle()` drives both the real opponent and the AI-controlled paddle in the menu demo. The automated tests call functions like `PredictBallX()` directly.

**Q13. What is the difference between `MovePaddle(Paddle paddle, ...)` and `MovePaddle(Paddle &paddle, ...)`?**
Without `&`, the function gets a copy, so changes are lost when it returns. With `&` (pass by reference), it changes the caller's real paddle. We use `const Ball &b` when a function only needs to read a big structure: no copying and no accidental changes.

**Q14. Give a function that returns a value and explain what the value means.**
`int UpdateBall(...)` returns `+1` if the ball left through the top (human scores), `-1` if it left through the bottom (AI scores) and `0` otherwise. The caller uses it: `if (result != 0) HandlePointScored(result);`.

### Arrays and structures

**Q15. How is the ball trail made?**
`Ball` contains an array `Vector2 trail[16]`. Every frame, a `for` loop shifts each position one place back and the newest goes into `trail[0]`. When drawing, older positions get smaller, fainter circles.

**Q16. How do the particles work without creating new objects?**
`Particle particles[160]` is a fixed pool. To spawn a particle we search for an inactive slot. Each frame active particles move, slow down and lose life. When `life` reaches 0 they become inactive and can be reused. No memory is allocated during play.

**Q17. Why use a structure for `Difficulty` and an array `DIFFICULTIES[3]`?**
Each difficulty has 8 related settings. Putting them in a structure and storing the three levels in an array makes a table. The AI just uses `DIFFICULTIES[difficultyIndex]`, with no if-else for each level, and tuning means editing one row.

### Collision detection and ball physics

**Q18. How do you detect a collision between the round ball and the rectangular paddle?**
Find the point of the paddle closest to the ball's centre by clamping the centre's x and y into the rectangle. If the distance from the centre to that point is ≤ the radius, they touch: `dx*dx + dy*dy <= r*r`. Comparing squared values avoids a slow square root.

**Q19. How does the hit position change the bounce angle?**
`hitOffset = (ballX − paddleCentre) / (paddleWidth/2)` gives −1 at the left edge, 0 at the centre and +1 at the right edge. Angle = hitOffset × 60°. Then `vx = speed·sin(angle)` and `vy = ±speed·cos(angle)`. *Follow-up:* "Why can't the ball move only sideways?" The angle is at most 60°, and cos 60° = 0.5, so at least half the speed is always vertical.

**Q20. How did you stop the ball getting stuck inside a paddle or bouncing twice?**
Three rules: (1) bounce only if the ball is moving *towards* that paddle; (2) bounce only if the ball hasn't passed the paddle's middle line; (3) after bouncing, move the ball so it sits just outside the paddle. After a bounce, the ball moves away, so rule 1 prevents a second bounce.

**Q21. What is tunnelling and how do you prevent it?**
A fast object can jump from one side of a thin object to the other in a single frame without ever overlapping it. We cap `dt` and split each frame's movement into sub-steps of at most 4 px (half the radius), which is much smaller than the 14 px paddle, so a collision can't be skipped.

**Q22. How do the walls reflect the ball?**
If the ball goes past the left limit, we mirror the overshoot back inside: `x = 2·minX − x`. Then we make `vx` positive. Mirroring (instead of just setting `x = minX`) keeps the path exact, so the AI's prediction matches reality.

### AI

**Q23. Explain how the AI predicts where the ball will arrive.**
Time to reach the paddle: `t = (paddleY − ballY) / vy`. In that time the ball travels `vx·t` horizontally. If it would hit a side wall first, the AI computes the time to that wall, flips `vx`, subtracts that time, and repeats in a `while` loop. Worked example: [AI-ALGORITHM.md](AI-ALGORITHM.md#3-predicting-wall-reflections-step-6).

**Q24. What makes Easy, Medium and Hard different?**
Easy: slow (270 px/s), reacts late (0.40 s), can't foresee wall bounces, large errors, 25 % chance of a big mistake. Medium: 330 px/s, 0.24 s, foresees 2 bounces, smaller errors. Hard: 370 px/s, 0.18 s, foresees 6 bounces, small errors, and aims its returns away from you.

**Q25. Why does the AI's error not change every frame?**
If it did, the target would jump around every frame and the paddle would shake unnaturally. The error is chosen once, when a new shot starts, so the AI moves smoothly to a slightly wrong place, like a human misjudging a shot.

**Q26. Is Hard unbeatable? How can a human win?**
No. Its paddle speed is limited (370 px/s versus your 520), and it has a reaction delay and errors. Hit the ball with your paddle's *edge* to make sharp-angled shots, and keep rallies going: the ball keeps speeding up, and eventually it arrives faster than the AI can move.

**Q27. Is this "real" AI? Does it use machine learning?**
It is rule-based AI: an agent that perceives (ball position/velocity), models the world (physics), predicts the future, and chooses actions towards a goal under constraints. It does **not** learn and doesn't use machine learning or neural networks. Most arcade game AI works this way.

**Q28. Does the AI cheat?**
No. It reads the same ball information a human sees on screen, moves with the same `MovePaddle()` function as the human, at a lower speed, and the ball treats both paddles identically. It never moves the ball or teleports. The automated test checks its speed limit every frame.

### Game-state management

**Q29. How does the game know which screen to show?**
The variable `gameState` holds the current `GameState`. `UpdateFrame()` runs only that state's input and logic, and `DrawFrame()` draws only that state's screen. `ChangeState()` switches state and starts a fade-in.

**Q30. What happens when you press R (restart)?**
`StartMatch()` resets scores, rally counters, particles, paddles, AI memory and the ball, sets the serve countdown, and changes to `STATE_PLAYING`. Everything a match needs is reset in one place.

**Q31. What happens if I switch browser tab during a match?**
Each frame we check `IsWindowFocused() && !IsWindowHidden()`. When that changes from true to false during play, the game pauses itself. We only react to the *change*, so after you press P it doesn't immediately pause again.

### Raylib, Emscripten, WebAssembly

**Q32. What is Raylib?**
A free, simple C library for games. It opens a window (or a canvas in the browser), reads the keyboard and mouse, draws shapes and text with the GPU (OpenGL/WebGL), and plays audio. Our game only uses its basic drawing, input and audio functions.

**Q33. What is WebAssembly, and what does Emscripten do?**
WebAssembly is a compact binary instruction format that browsers can run at near-native speed. Emscripten is a compiler toolchain (based on Clang/LLVM) that turns C/C++ into WebAssembly, plus a JavaScript file that connects it to browser features (canvas/WebGL, keyboard, audio).

**Q34. Why does the browser version use `emscripten_set_main_loop` instead of `while`?**
A browser tab runs one thread for page code. An endless `while` loop would freeze the page, and nothing would ever be drawn. Instead, we give the browser our `UpdateDrawFrame` function, and it calls it once per screen refresh (requestAnimationFrame). The desktop version still uses a normal `while` loop. `#if defined(__EMSCRIPTEN__)` chooses which.

**Q35. Why is sound only started after a key press?**
Browsers block audio until the user interacts with the page (autoplay policy). On desktop we call `InitAudioDevice()` on the first Enter/Space/click. In the browser, the page (`web/shell.html`) unlocks Web Audio inside the first tap, click or key press, and the C++ code asks it to play a sound by number (`PlayGameSound(SOUND_PADDLE)` → `PlayWebSound`). We did this because Raylib's web audio mixes sound on the main thread, which caused delays and missing sounds on phones. The game works fine without sound.

### GitHub Actions and GitHub Pages

**Q36. Why build in the cloud instead of on your PC?**
The old local compiler (TDM-GCC 4.9.2) was incompatible with modern Raylib, and Windows Smart App Control blocked locally built programs and MSYS2. GitHub Actions runs the build on a free Linux machine in the cloud, so nothing needs to be installed or executed locally, and every build is reproducible.

**Q37. What does the workflow file do, step by step?**
On every push to `main`: check out the code → install Emscripten 5.0.3 → restore the cached Raylib build → run `build-web.sh` (build Raylib 6.2 for the web, compile and run the self-tests, compile the game) → upload `dist/` → deploy to GitHub Pages.

**Q38. What happens if the code has an error or a test fails?**
The compiler or the test program exits with an error code, `set -e` in the script stops immediately, the job turns red, and the deploy job never runs, so a broken build is never published.

**Q39. What is GitHub Pages, and why are relative paths important?**
A free static-website host. Our site lives in a sub-folder (`/pong-claude-code/`), so the page loads `index.js` with a relative path. An absolute path like `/index.js` would look in the wrong place. Relative paths also let the game move into a future arcade site (e.g. `/pong/`) unchanged.

**Q40. Why pin specific versions (Raylib 6.2, Emscripten 5.0.3)?**
So the build gives the same result today and in six months. "Latest" versions can change and break a build without any change to our code. Emscripten 5.0.3 is the version Raylib 6.2's own CI uses, so the pair is known to work together.

---

## Part C: Harder follow-up questions an examiner might ask

1. **"What would happen without the `dt` cap?"** After a long pause (for example, the tab in the background), `GetFrameTime()` could return several seconds, and the ball would move hundreds of pixels at once, possibly far outside the arena. The cap limits one frame to 1/30 s.
2. **"Why compare squared distances in the collision check?"** `sqrt` is slower, and if both sides are non-negative, `a ≤ b` ⇔ `a² ≤ b²`.
3. **"Your AI re-predicts every frame. Isn't that expensive?"** At most a few loop iterations (one per bounce), 60 times per second: negligible. The dot-grid background is more work than the AI.
4. **"How could you make the AI smarter?"** Predict *where the human will be* and aim the return at the far side; add the paddle's motion to the ball ("spin"); adapt difficulty to the player's score (dynamic difficulty).
5. **"How would you make it learn?"** Record the human's shots and adjust the AI's settings, for example with reinforcement learning. That would be a machine-learning extension, which this project deliberately doesn't claim.
6. **"Why does Easy ignore wall bounces but still return many shots?"** It re-predicts every frame. After the ball actually bounces, the new straight-line prediction is correct, so Easy catches up late, if its speed allows.
7. **"Where could integer division cause a bug?"** `(float)i / frameCount` in `CreateToneSound`: without the cast, `i / frameCount` would be integer division and always 0. The same reason explains `(float)rand() / (float)RAND_MAX` in `RandomFloat`.
8. **"How do you know the prediction is correct?"** `tests/selftest.cpp` compares `PredictBallX()` with a slow, independent step-by-step simulation on 300 random shots, and checks two hand-calculated examples.
9. **"What does `-sUSE_GLFW=3` mean?"** Raylib's web platform uses the GLFW API for window and input. That flag tells Emscripten to provide its browser implementation of GLFW.
10. **"Why is the canvas 600×800 but bigger on screen?"** The game always draws at 600×800. CSS scales the canvas to fit the window while keeping the 3:4 shape, so the game logic never has to handle different screen sizes.
