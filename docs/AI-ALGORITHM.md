# How the Machine Thinks: The AI Algorithm

The computer opponent is a **rule-based (algorithm-based) AI**. It does not learn and it does not use machine learning or neural networks. It follows fixed rules written in C++. The rules use maths to **predict the future** position of the ball and plan a move, the way a good human player does in their head.

All the code is in `src/pong.cpp`, section **9. ARTIFICIAL INTELLIGENCE**:

- `PredictBallX()` predicts where the ball will arrive.
- `UpdateAIPaddle()` decides what to do each frame and moves the paddle.
- `DIFFICULTIES[]` is the table of settings for Easy, Medium and Hard.

---

## 1. The big picture (8 steps every frame)

| # | Step | Code |
|---|---|---|
| 1 | Read the ball's position `(x, y)` | `b.position` |
| 2 | Read its velocity `(vx, vy)` in pixels per second | `b.velocity` |
| 3 | Is it coming towards me? The AI is at the top, so "coming" means `vy < 0` | `incoming` |
| 4 | How long until it reaches my paddle? `time = distance / speed` | `timeToTarget` |
| 5 | Where will it be horizontally at that moment? | `x += vx * time` |
| 6 | Account for bounces off the left/right walls | `while` loop |
| 7 | Choose a target (prediction + this shot's error + tactical offset) | `brain.targetX` |
| 8 | Move towards the target, never faster than the speed limit | `MovePaddle(...)` |

When the ball is moving **away**, the AI returns to a defensive spot near the centre, leaning a little towards the ball's side:

```cpp
brain.targetX = ARENA_CENTER_X + (b.position.x - ARENA_CENTER_X) * 0.25f;
```

## 2. The interception calculation (step 4 and 5)

The ball moves in a straight line at constant velocity between bounces, so:

```
time to reach the paddle  t = (targetY - y) / vy
horizontal position then  x_new = x + vx * t
```

**Worked example (no walls).** The ball is at (300, 400) moving with velocity (100, −300) px/s. The AI's contact line is at y = 200.

- t = (200 − 400) / (−300) = 0.667 s
- x_new = 300 + 100 × 0.667 = **366.7**

The AI moves its paddle centre to x ≈ 367. (This exact case is checked automatically in `tests/selftest.cpp`.)

If `t` is negative, the ball is moving away and there is nothing to intercept.

## 3. Predicting wall reflections (step 6)

The ball's centre can only travel between `minX = 32` and `maxX = 568` (the arena walls at 24 and 576, plus/minus the ball radius 8). When it reaches a wall, its horizontal speed flips sign (`vx = -vx`). Its vertical speed and the timing are unchanged.

The AI simulates this with a **while loop**, one wall at a time:

```cpp
while (timeLeft > 0.0f && vx != 0.0f) {
    float wallX = (vx > 0.0f) ? maxX : minX;   // which wall is it heading to?
    float timeToWall = (wallX - x) / vx;      // how long to get there?

    if (timeToWall >= timeLeft || bounces >= maxBounces) {
        x += vx * timeLeft;                   // reaches the paddle first
        timeLeft = 0.0f;
    } else {
        x = wallX;                            // go to the wall...
        vx = -vx;                             // ...bounce...
        timeLeft -= timeToWall;               // ...and continue with the time left
        bounces++;
    }
}
```

**Worked example (one bounce).** Ball at (500, 700), velocity (500, −300). Contact line y = 124.

- Total time: t = (124 − 700) / (−300) = 1.92 s
- Time to the right wall: (568 − 500) / 500 = 0.136 s → bounce, 1.784 s left, now vx = −500
- Time to the left wall: (32 − 568) / (−500) = 1.072 s → bounce, 0.712 s left, now vx = +500
- Final: x = 32 + 500 × 0.712 = **388**

A straight-line guess with no bounces would say 500 + 500 × 1.92 = 1460, which is off the screen, so it gets clamped to 568. That is wrong by 180 px. That is exactly the mistake **Easy** makes, because it cannot foresee bounces (`maxWallBounces = 0`). **Hard** can foresee up to 6 bounces and gets 388. The self-test checks both results, and compares `PredictBallX()` with a slow step-by-step simulation on 300 random shots.

**Limited vision.** If the ball would need more bounces than `maxBounces`, the AI assumes it carries straight on. As the ball actually bounces, the AI re-predicts from the new position on the next frame, so a weaker AI corrects itself **late**, like a beginner.

## 4. Choosing the target (step 7)

```cpp
brain.targetX = predictedX + brain.aimError + brain.strikeOffset;
```

- **`predictedX`**: the maths above.
- **`aimError`**: a deliberate imperfection, chosen **once when a new shot starts** (when the ball turns towards the AI), not every frame. That keeps the paddle's movement smooth and natural:
  ```cpp
  brain.aimError = RandomFloat(-level.maxAimError, level.maxAimError);
  if (rand() % 100 < level.mistakeChance) brain.aimError *= 2.5f;   // a big misjudgement
  ```
- **`strikeOffset`** (Hard only): the paddle is 104 px wide and the ball leaves at a sharper angle the further from the centre it hits. Hard deliberately offsets itself by a quarter paddle width so its return travels **away from the side where the human is standing**:
  ```cpp
  brain.strikeOffset = (opponentX < ARENA_CENTER_X) ? -offset : offset;
  ```
  If the human is on the left, the AI hits the ball with its paddle's right half, which sends the ball to the right.

## 5. Moving within physical limits (step 8)

The AI uses the same movement function as the human and is also clamped to the arena. Each frame it may move **at most `paddleSpeed × dt` pixels**:

```cpp
float distance = brain.targetX - paddle.x;
float maxStep  = level.paddleSpeed * dt;
MovePaddle(paddle, ClampValue(distance, -maxStep, maxStep));
```

It never teleports, never changes the ball, and the ball physics treat both paddles identically. The self-test checks every frame of 180 simulated rallies to confirm the speed limit is never exceeded.

## 6. Reaction time

Real players need a moment to react. When a new shot starts, the AI waits `reactionTime` seconds before it begins tracking the new prediction:

```cpp
if (brain.reactionTimer > 0.0f) brain.reactionTimer -= dt;   // still "reacting"
```

## 7. How difficulty changes behaviour

| Setting | Easy | Medium | Hard | Effect |
|---|---|---|---|---|
| `paddleSpeed` | 270 | 330 | 370 px/s | How far it can reach in time. The human has 520 px/s |
| `reactionTime` | 0.40 | 0.24 | 0.18 s | Delay before it reacts to a new shot |
| `maxWallBounces` | 0 | 2 | 6 | How far ahead it can see (bank shots fool Easy) |
| `maxAimError` | 40 | 26 | 20 px | Normal positioning error per shot |
| `mistakeChance` | 25 | 12 | 8 % | Chance the error is multiplied by 2.5 |
| `aimsAway` | no | no | yes | Tactical angled returns |

**Why Hard is beatable:**

1. Its paddle speed is limited. A wide-angle shot near the end of a long rally (the ball speeds up by 22 px/s every hit, up to 860 px/s) can arrive faster than it can move.
2. It still has a reaction delay and a per-shot error.
3. Its aggressive edge hits sometimes combine with its error into a miss.

**Calibration.** The values were tuned with a step-by-step simulation in which the AI played thousands of points against two simulated "human" players. These are bots with a 520 px/s paddle, human-like reaction times (0.22–0.30 s) and aiming errors. Results with the final values:

| Simulated player | vs Easy | vs Medium | vs Hard |
|---|---|---|---|
| Casual player | wins 99 % of matches | wins 87 % | wins 0 %, but scores ~22 % of points |
| Good player | wins 100 % | wins 100 % | wins **31 %** of matches |

Real humans are less consistent than these bots, so treat these numbers as a guide to the *ordering* (Easy < Medium < Hard, Hard beatable), not exact win rates.

## 8. Why this counts as AI (and what it is not)

In AI terms, the opponent is a **rational agent**:

- it **perceives** its environment (ball position and velocity, opponent position)
- it **models** the world (a physics model of straight-line motion and wall reflection)
- it **predicts** future states (where and when the ball will arrive)
- it **decides** on an action that serves its goal (intercept the ball and angle the return away from the opponent)
- it **acts** under physical constraints (speed limit, reaction time)

This is classic **algorithm-based / rule-based AI**, the same family as the AI in most commercial arcade games. It is **not** machine learning: nothing is trained, and it does not improve from experience. Its "personality" at each difficulty comes from carefully chosen, documented imperfections.
