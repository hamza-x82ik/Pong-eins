# Programming Fundamentals Concepts Used in the Game

Every concept below is used because the game needs it. Code examples are copied from `src/pong.cpp`. Search for the function name to find each one.

The file is organised in numbered sections:
1 Constants · 2 Structures · 3 Difficulty table · 4 Global state · 5 Helpers · 6 Audio · 7 Particles · 8 Physics · 9 AI · 10 Match/state management · 11 Drawing · 12 `main()`

---

## 1. Variables and constants

**Where:** Section 1 (constants), Section 4 (global variables), local variables everywhere.
**Why:** Constants give names to important numbers (screen size, speeds, winning score), so the code is readable and easy to tune. Variables store values that change, like scores and timers.

```cpp
const int   WINNING_SCORE  = 3;
const float BALL_MAX_SPEED = 860.0f;

int   playerScore = 0;
float serveTimer  = 0.0f;
```

## 2. Data types

| Type | Used for | Example |
|---|---|---|
| `int` | whole numbers: scores, counters, array indexes | `int rallyHits = 0;` |
| `float` | positions, speeds, time (need decimals) | `float shakeTimer = 0.0f;` |
| `double` | extra precision in the reference simulation (tests) | `double x = position.x;` |
| `bool` | yes/no facts | `bool soundMuted = false;` |
| `const char *` | text | `const char *name;` in `Difficulty` |
| `short` | 16-bit audio samples | `short *samples` in `CreateToneSound` |
| `enum` | a fixed set of named states | `enum GameState { STATE_MENU, STATE_PLAYING, ... };` |
| Raylib structs | `Vector2`, `Rectangle`, `Color`, `Sound` | `Vector2 velocity;` |

**Type casting** turns a float into an int when drawing needs whole pixels: `DrawText(text, (int)(centerX - width / 2.0f), (int)y, fontSize, color);`

## 3. Arithmetic operators (`+ - * / %`)

**Where:** `PredictBallX`, `BounceOffPaddle`, `UpdateFrame`.

```cpp
float timeToTarget = (targetY - position.y) / velocity.y;   // time = distance / speed
x += vx * timeLeft;                                        // distance = speed * time
difficultyIndex = (difficultyIndex + 1) % DIFFICULTY_COUNT; // % wraps 2 -> 0
```

## 4. Relational operators (`< > <= >= == !=`)

**Where:** collision, scoring and boundary checks.

```cpp
if (b.position.y < ARENA_TOP) return 1;          // ball left through the top
if (playerScore >= WINNING_SCORE) { ... }        // victory?
return (dx * dx + dy * dy) <= BALL_RADIUS * BALL_RADIUS;   // circle touches paddle?
```

## 5. Logical operators (`&& || !`)

**Where:** input handling and the collision rules in `UpdateBall`.

```cpp
if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) direction -= 1.0f;   // either key works

// bounce only if moving down AND not past the paddle's middle AND touching it
if (movingDown && b.position.y < bottomPaddle.y + bottomPaddle.height / 2.0f
    && BallTouchesPaddle(b, bottomPaddle)) { ... }

if (incoming && !brain.ballWasIncoming) { ... }   // a NEW shot has started
```

## 6. `if`, `if-else` and `else-if`

**Where:** `ClampValue` (if / else-if), `HandlePointScored` (if-else, then an else-if chain), `UpdateFrame` (else-if chain choosing the game state).

```cpp
float ClampValue(float value, float minValue, float maxValue)
{
    if (value < minValue) return minValue;
    else if (value > maxValue) return maxValue;
    return value;
}

if (playerScore >= WINNING_SCORE) {
    ChangeState(STATE_VICTORY);
} else if (computerScore >= WINNING_SCORE) {
    ChangeState(STATE_DEFEAT);
} else {
    serveTimer = SERVE_DELAY;
}
```

The **conditional (ternary) operator** is a short if-else: `float wallX = (vx > 0.0f) ? maxX : minX;`

## 7. `for` loops

**Where:** particles, trail, buttons, score pips, audio sample generation, the physics sub-steps.

```cpp
// Physics sub-steps: move the ball in small pieces so it can't skip through a paddle
for (int step = 0; step < steps; step++) { ... }

// Shift the trail array: every old position moves one place back
for (int i = TRAIL_LENGTH - 1; i > 0; i--) ball.trail[i] = ball.trail[i - 1];
```

## 8. `while` loops

**Where:** `PredictBallX` (AI bounce prediction) and the desktop game loop in `main()`.
**Why `while`?** We do not know in advance how many wall bounces there will be. The loop runs *while* there is time left.

```cpp
while (timeLeft > 0.0f && vx != 0.0f) { ... bounce or finish ... }

while (!WindowShouldClose()) {      // desktop version: run until the window closes
    UpdateDrawFrame();
}
```

## 9. Nested loops

**Where:** `DrawBackground` (dot grid: rows × columns) and `DrawGlowText` (3 × 3 offsets for the glow).

```cpp
for (float y = ARENA_TOP + 16.0f; y < ARENA_BOTTOM; y += spacing) {
    for (float x = ARENA_LEFT + 20.0f; x < ARENA_RIGHT; x += spacing) {
        float distance = sqrtf(dx * dx + dy * dy);      // dots near the ball glow
        ...
    }
}
```

## 10. Functions

The program is split into about 40 small functions, each with one job: `MovePaddle`, `BallTouchesPaddle`, `BounceOffPaddle`, `UpdateBall`, `PredictBallX`, `UpdateAIPaddle`, `StartMatch`, `DrawPaddle`, and so on. `UpdateDrawFrame()` calls `UpdateFrame()` (logic) and then `DrawFrame()` (graphics).

## 11. Parameters and return values

| Function | Parameters | Returns |
|---|---|---|
| `float ClampValue(float value, float minValue, float maxValue)` | value + limits | the limited value |
| `float PredictBallX(Vector2 position, Vector2 velocity, float targetY, int maxBounces)` | ball state, target line, vision limit | predicted x |
| `bool BallTouchesPaddle(const Ball &b, const Paddle &paddle)` | ball, paddle | `true` if touching |
| `int UpdateBall(Ball &b, Paddle &topPaddle, Paddle &bottomPaddle, float dt)` | objects + frame time | `+1` human scored, `-1` AI scored, `0` nothing |
| `Rectangle OverlayButtonRect(int index)` | button number | its rectangle |

**Pass by reference (`&`)** lets a function change the caller's variable. `MovePaddle(Paddle &paddle, float distance)` moves the real paddle, not a copy. **`const &`** passes large structures efficiently without allowing changes (`const Ball &b`).

## 12. Arrays

| Array | Purpose |
|---|---|
| `Vector2 trail[TRAIL_LENGTH]` (inside `Ball`) | last 16 ball positions → glowing trail |
| `Particle particles[MAX_PARTICLES]` | pool of 160 sparks reused for effects |
| `const Difficulty DIFFICULTIES[3]` | an **array of structures**: one row per difficulty |
| `float scorePulse[2]` | score animation for human `[0]` and machine `[1]` |
| `const char *labels[] = { "RESUME", "RESTART", "MAIN MENU" };` | button texts passed to `DrawOverlay` |

```cpp
const Difficulty &level = DIFFICULTIES[difficultyIndex];   // pick the current row
```

## 13. Structures (`struct`)

Structures group related variables into one type:

```cpp
struct Paddle {
    float x;          // horizontal centre
    float y;          // top edge
    float width;
    float height;
    float flash;      // hit effect
    Color color;
};
```

The game defines `Paddle`, `Ball`, `Particle`, `Difficulty` and `AIBrain`, and uses Raylib's `Vector2`, `Rectangle`, `Color`, `Camera2D`, `Wave` and `Sound`. A structure can contain an array (`Ball::trail`) and other structures (`Ball::position` is a `Vector2`).

## 14. Boolean expressions

```cpp
bool incoming = isTopPaddle ? (b.velocity.y < 0.0f) : (b.velocity.y > 0.0f);
bool betweenMatches = (gameState == STATE_MENU || gameState == STATE_VICTORY || gameState == STATE_DEFEAT);
bool focused = IsWindowFocused() && !IsWindowHidden();
```

## 15. Mathematical calculations

| Maths | Where | Purpose |
|---|---|---|
| distance = speed × time, time = distance / speed | `PredictBallX`, `MovePaddle` | prediction, frame-rate independence |
| trigonometry `sinf`, `cosf` | `BounceOffPaddle`, `LaunchBall` | turn an angle into x/y velocity |
| Pythagoras `dx² + dy² ≤ r²` | `BallTouchesPaddle`, `DrawBackground` | circle collision, glow distance |
| reflection `x = 2·wall − x` | `UpdateBall` | mirror the ball back inside the wall |
| linear interpolation | `CreateToneSound` | sliding sound frequency |
| degrees → radians `* DEG2RAD` | constants | C++ trig uses radians |

```cpp
float hitOffset = (b.position.x - paddle.x) / (paddle.width / 2.0f);   // -1 .. +1
float angle = hitOffset * MAX_BOUNCE_ANGLE;                            // up to 60°
b.velocity.x = b.speed * sinf(angle);
b.velocity.y = newDirectionY * b.speed * cosf(angle);
```

## 16. Conditional decision-making (the AI)

`UpdateAIPaddle` is a chain of decisions: *Is the ball coming? Is it a new shot? Am I still reacting? Where will it land? How far may I move this frame?* See [AI-ALGORITHM.md](AI-ALGORITHM.md).

## 17. Game-state management

An `enum` lists every screen, and one variable remembers the current one:

```cpp
enum GameState { STATE_MENU, STATE_PLAYING, STATE_PAUSED, STATE_VICTORY, STATE_DEFEAT };
GameState gameState = STATE_MENU;
```

`UpdateFrame()` uses an if / else-if chain to run only the current state's logic. `ChangeState()` switches state and starts a fade, and `StartMatch()` / `GoToMenu()` reset every variable needed for a clean start.

```
          ENTER / click PLAY                 P / ESC
  MENU ───────────────────────▶ PLAYING ◀──────────────▶ PAUSED
   ▲                              │  3 points              │ ESC
   │ ESC                          ▼                        ▼
   └──────────────── VICTORY / DEFEAT ──── ENTER / R ──▶ PLAYING (new match)
```
