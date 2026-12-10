// =====================================================================
//  PONG: HUMAN VS MACHINE
//  A vertical Pong game written in C++ with Raylib.
//  The human (cyan paddle, bottom) plays against a rule-based AI
//  (red paddle, top) that predicts where the ball will arrive.
//
//  Build for the browser : see build-web.sh (Emscripten + WebAssembly)
//  Programming Fundamentals course project - NUTECH, BS AI (Semester 1)
// =====================================================================

#include "raylib.h"
#include <cmath>     // sinf, cosf, fabsf, ceilf
#include <cstdlib>   // rand, srand, malloc
#include <ctime>     // time (random seed)

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>   // emscripten_set_main_loop for the browser
#endif

// ---------------------------------------------------------------------
// 1. CONSTANTS - every important number lives here so it is easy to tune
// ---------------------------------------------------------------------
const int   SCREEN_WIDTH  = 600;
const int   SCREEN_HEIGHT = 800;

// The playing field (arena) inside the window
const float ARENA_LEFT   = 24.0f;
const float ARENA_RIGHT  = 576.0f;
const float ARENA_TOP    = 72.0f;
const float ARENA_BOTTOM = 776.0f;
const float ARENA_CENTER_X = (ARENA_LEFT + ARENA_RIGHT) / 2.0f;
const float ARENA_CENTER_Y = (ARENA_TOP + ARENA_BOTTOM) / 2.0f;

const float PADDLE_WIDTH  = 104.0f;
const float PADDLE_HEIGHT = 14.0f;
const float PLAYER_PADDLE_Y   = ARENA_BOTTOM - 44.0f;   // top edge of the human paddle
const float COMPUTER_PADDLE_Y = ARENA_TOP + 30.0f;      // top edge of the AI paddle
const float PLAYER_SPEED      = 520.0f;                 // pixels per second

const float BALL_RADIUS      = 8.0f;
const float BALL_START_SPEED = 360.0f;
const float BALL_SPEED_STEP  = 22.0f;     // speed gained on every paddle hit
const float BALL_MAX_SPEED   = 860.0f;
const float MAX_BOUNCE_ANGLE = 60.0f * DEG2RAD;   // edge hits leave at 60 degrees

// Speed ramp: the longer the ball is in play during a match, the faster
// everything gets (ball, both paddles). Resets when a new match starts.
const float SPEEDUP_INTERVAL = 12.0f;     // seconds of play between speed-ups
const float SPEEDUP_STEP     = 0.08f;     // +8% each time
const float MAX_SPEED_LEVEL  = 1.5f;      // never more than 1.5x the normal speed

// Touch: the paddle follows the finger almost instantly (40 px per frame at 60 FPS)
const float TOUCH_FOLLOW_SPEED = 2400.0f;

const int   WINNING_SCORE  = 3;
const float SERVE_DELAY    = 1.5f;        // countdown before each serve (seconds)
const float MAX_FRAME_TIME = 1.0f / 30.0f;// clamp delta time so a lag spike can't break physics

const int TRAIL_LENGTH  = 16;
const int MAX_PARTICLES = 160;

// Colour palette (neon arcade style)
const Color COLOR_BACKGROUND = { 6, 9, 22, 255 };
const Color COLOR_PANEL      = { 12, 18, 40, 255 };
const Color COLOR_HUMAN      = { 0, 234, 255, 255 };   // neon cyan
const Color COLOR_MACHINE    = { 255, 46, 88, 255 };   // neon crimson
const Color COLOR_BALL       = { 245, 250, 255, 255 };
const Color COLOR_TEXT       = { 220, 232, 255, 255 };
const Color COLOR_DIM_TEXT   = { 120, 140, 180, 255 };

// ---------------------------------------------------------------------
// 2. STRUCTURES - group related data together
// ---------------------------------------------------------------------
struct Paddle {
    float x;          // horizontal CENTRE of the paddle
    float y;          // top edge of the paddle
    float width;
    float height;
    float flash;      // 1.0 right after a hit, fades to 0 (visual effect)
    Color color;
};

struct Ball {
    Vector2 position;
    Vector2 velocity;                 // pixels per second
    float   speed;                    // length of the velocity vector
    Vector2 trail[TRAIL_LENGTH];      // recent positions, used to draw the trail
};

struct Particle {
    Vector2 position;
    Vector2 velocity;
    float   life;       // seconds left to live
    float   maxLife;
    float   size;
    Color   color;
    bool    active;
};

// Everything that makes one difficulty level different from another
struct Difficulty {
    const char *name;
    float paddleSpeed;      // AI paddle speed limit (pixels per second)
    float reactionTime;     // delay before the AI reacts to a new shot (seconds)
    float maxAimError;      // largest random positioning error (pixels)
    int   maxWallBounces;   // how many wall reflections the AI can foresee
    int   mistakeChance;    // % chance of a big misjudgement on a shot
    bool  aimsAway;         // true = AI angles its return away from the human
    Color color;
};

// The AI's "memory" between frames
struct AIBrain {
    float targetX;          // where the AI wants its paddle centre to be
    float reactionTimer;    // counts down while the AI is still "reacting"
    float aimError;         // error chosen once per shot (keeps movement stable)
    float strikeOffset;     // deliberate off-centre hit to create an angle
    bool  ballWasIncoming;  // was the ball moving towards the AI last frame?
};

enum GameState { STATE_MENU, STATE_PLAYING, STATE_PAUSED, STATE_VICTORY, STATE_DEFEAT };

// ---------------------------------------------------------------------
// 3. DIFFICULTY TABLE - an array of structures
// ---------------------------------------------------------------------
const int DIFFICULTY_COUNT = 3;
const Difficulty DIFFICULTIES[DIFFICULTY_COUNT] = {
    //  name      speed  react  error bounces mistake% aimsAway  colour
    { "EASY",     270.0f, 0.40f, 40.0f, 0,  25, false, { 80, 255, 160, 255 } },
    { "MEDIUM",   330.0f, 0.24f, 26.0f, 2,  12, false, { 255, 200, 60, 255 } },
    { "HARD",     370.0f, 0.18f, 20.0f, 6,   8, true,  { 255, 70, 110, 255 } },
};

// ---------------------------------------------------------------------
// 4. GLOBAL GAME STATE
//    In the browser, Emscripten calls UpdateDrawFrame() once per frame,
//    so the game data must live outside that function to survive between frames.
// ---------------------------------------------------------------------
GameState gameState = STATE_MENU;
int   difficultyIndex = 1;            // 0 = Easy, 1 = Medium, 2 = Hard
int   playerScore = 0;
int   computerScore = 0;
int   rallyHits = 0;                  // paddle hits in the current rally
int   longestRally = 0;
int   serveDirection = 1;             // +1 = towards human, -1 = towards AI
float serveTimer = 0.0f;

Paddle  playerPaddle;
Paddle  computerPaddle;
Ball    ball;
AIBrain computerBrain;
AIBrain demoBrain;                    // drives the bottom paddle in the menu demo
Particle particles[MAX_PARTICLES];

float gameTime = 0.0f;                // total running time (for animations)
float shakeTimer = 0.0f;              // screen shake after a point
float transitionAlpha = 0.0f;         // fade between screens
float scorePulse[2] = { 0.0f, 0.0f }; // [0] human, [1] machine
bool  windowWasFocused = true;
float speedLevel = 1.0f;              // speed multiplier: 1.0 at the start of a match, up to MAX_SPEED_LEVEL
float playTime = 0.0f;                // seconds the ball has been in play this match
float speedUpFlash = 0.0f;            // shows "SPEED UP!" for a moment after a speed-up

// Touch input (phones and tablets). Raylib reports how many fingers are on
// the screen; a "tap" is the frame where that count goes from 0 to 1+.
bool  touchWasDown = false;
bool  touchTapped = false;            // true only on the frame a finger lands
bool  usingTouch = false;             // becomes true after the first touch (changes the hints)

// Optional procedural audio (starts only after the player presses a key/click)
// The order of this enum must match the tone list in web/shell.html
enum SoundId { SOUND_PADDLE, SOUND_WALL, SOUND_SCORE, SOUND_LOSE, SOUND_WIN, SOUND_COUNT };
bool  audioTried = false;
bool  audioReady = false;
bool  soundMuted = false;
Sound sounds[SOUND_COUNT];            // desktop build only (the browser uses Web Audio, see below)

// Clickable buttons (shared by the input code and the drawing code)
const Rectangle PLAY_BUTTON = { 200.0f, 560.0f, 200.0f, 56.0f };
const Rectangle PAUSE_BUTTON = { 112.0f, 12.0f, 48.0f, 40.0f };   // on-screen pause (for touch screens)

Rectangle DifficultyButtonRect(int index)
{
    return Rectangle{ 60.0f + index * 165.0f, 478.0f, 150.0f, 46.0f };
}

Rectangle OverlayButtonRect(int index)
{
    return Rectangle{ 190.0f, 440.0f + index * 66.0f, 220.0f, 52.0f };
}

// ---------------------------------------------------------------------
// 5. SMALL HELPER FUNCTIONS
// ---------------------------------------------------------------------
float ClampValue(float value, float minValue, float maxValue)
{
    if (value < minValue) return minValue;
    else if (value > maxValue) return maxValue;
    return value;
}

float RandomFloat(float minValue, float maxValue)
{
    return minValue + (maxValue - minValue) * ((float)rand() / (float)RAND_MAX);
}

Rectangle GetPaddleRect(const Paddle &paddle)
{
    return Rectangle{ paddle.x - paddle.width / 2.0f, paddle.y, paddle.width, paddle.height };
}

#if defined(__EMSCRIPTEN__)
// Browser: ask the web page (web/shell.html) to play the sound with the Web
// Audio API. Its sounds start instantly on phones and never stutter when a
// frame is slow (Raylib's web audio mixes on the main thread and lags on mobile).
EM_JS(void, PlayWebSound, (int id), {
    if (typeof window !== "undefined" && window.PongAudio) window.PongAudio.play(id);
});
#endif

void PlayGameSound(SoundId id)
{
    if (soundMuted) return;
#if defined(__EMSCRIPTEN__)
    PlayWebSound((int)id);
#else
    if (audioReady) PlaySound(sounds[id]);
#endif
}

// ---------------------------------------------------------------------
// 6. AUDIO - sounds are generated mathematically (no audio files needed)
// ---------------------------------------------------------------------
Sound CreateToneSound(float startFrequency, float endFrequency, float duration, float volume)
{
    const int sampleRate = 44100;
    int frameCount = (int)(duration * sampleRate);
    short *samples = (short *)malloc(frameCount * sizeof(short));
    float phase = 0.0f;

    for (int i = 0; i < frameCount; i++) {
        float progress  = (float)i / frameCount;                        // 0 -> 1
        float frequency = startFrequency + (endFrequency - startFrequency) * progress;
        phase += 2.0f * PI * frequency / sampleRate;
        float envelope = (1.0f - progress) * (1.0f - progress);          // quick fade-out
        float square   = (sinf(phase) >= 0.0f) ? 1.0f : -1.0f;           // retro "chip" tone
        float sample   = 0.7f * sinf(phase) + 0.3f * square;
        samples[i] = (short)(sample * envelope * volume * 32000.0f);
    }

    Wave wave = { (unsigned int)frameCount, (unsigned int)sampleRate, 16, 1, samples };
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);   // frees the samples array
    return sound;
}

void EnsureAudio()
{
    // Desktop: start Raylib audio after the first key press / click.
    // Browser: nothing to do here - the web page unlocks Web Audio itself
    // inside the first tap/click/key press, which phones require.
#if !defined(__EMSCRIPTEN__)
    if (audioTried) return;
    audioTried = true;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;     // game stays fully playable without audio
    sounds[SOUND_PADDLE] = CreateToneSound(520.0f, 760.0f, 0.08f, 0.45f);
    sounds[SOUND_WALL]   = CreateToneSound(300.0f, 260.0f, 0.05f, 0.30f);
    sounds[SOUND_SCORE]  = CreateToneSound(420.0f, 980.0f, 0.35f, 0.45f);
    sounds[SOUND_LOSE]   = CreateToneSound(420.0f, 140.0f, 0.40f, 0.45f);
    sounds[SOUND_WIN]    = CreateToneSound(500.0f, 1500.0f, 0.80f, 0.50f);
    audioReady = true;
#endif
}

// ---------------------------------------------------------------------
// 7. PARTICLES - small sparks for hits and celebrations
// ---------------------------------------------------------------------
void SpawnParticles(Vector2 origin, int count, Color color, float speed, float directionY)
{
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
        if (particles[i].active) continue;          // find a free slot
        float angle = RandomFloat(0.0f, 2.0f * PI);
        float power = RandomFloat(0.3f, 1.0f) * speed;
        particles[i].position = origin;
        particles[i].velocity = { cosf(angle) * power, sinf(angle) * power * 0.6f + directionY * power * 0.6f };
        particles[i].maxLife  = RandomFloat(0.35f, 0.9f);
        particles[i].life     = particles[i].maxLife;
        particles[i].size     = RandomFloat(1.5f, 3.5f);
        particles[i].color    = color;
        particles[i].active   = true;
        spawned++;
    }
}

void UpdateParticles(float dt)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        particles[i].life -= dt;
        if (particles[i].life <= 0.0f) { particles[i].active = false; continue; }
        particles[i].position.x += particles[i].velocity.x * dt;
        particles[i].position.y += particles[i].velocity.y * dt;
        particles[i].velocity.x *= 0.97f;    // air friction
        particles[i].velocity.y *= 0.97f;
    }
}

// ---------------------------------------------------------------------
// 8. BALL AND PADDLE PHYSICS
// ---------------------------------------------------------------------
void ResetBall()
{
    ball.position = { ARENA_CENTER_X, ARENA_CENTER_Y };
    ball.velocity = { 0.0f, 0.0f };
    ball.speed = 0.0f;
    for (int i = 0; i < TRAIL_LENGTH; i++) ball.trail[i] = ball.position;
}

void LaunchBall(int directionY)
{
    float angle = RandomFloat(-25.0f, 25.0f) * DEG2RAD;   // small random serve angle
    ball.speed = BALL_START_SPEED * speedLevel;          // serves get faster as the match goes on
    ball.velocity.x = ball.speed * sinf(angle);
    ball.velocity.y = directionY * ball.speed * cosf(angle);
    rallyHits = 0;
}

// Moves a paddle sideways by 'distance' pixels and keeps it inside the arena
void MovePaddle(Paddle &paddle, float distance)
{
    paddle.x += distance;
    float halfWidth = paddle.width / 2.0f;
    paddle.x = ClampValue(paddle.x, ARENA_LEFT + halfWidth, ARENA_RIGHT - halfWidth);
}

// Circle-versus-rectangle test: find the closest point of the paddle to the
// ball centre; they touch if that point is within one radius of the centre.
bool BallTouchesPaddle(const Ball &b, const Paddle &paddle)
{
    Rectangle rect = GetPaddleRect(paddle);
    float closestX = ClampValue(b.position.x, rect.x, rect.x + rect.width);
    float closestY = ClampValue(b.position.y, rect.y, rect.y + rect.height);
    float dx = b.position.x - closestX;
    float dy = b.position.y - closestY;
    return (dx * dx + dy * dy) <= BALL_RADIUS * BALL_RADIUS;
}

// Reflect the ball off a paddle. Where it hits decides the new angle:
// centre -> straight, edges -> up to MAX_BOUNCE_ANGLE.
void BounceOffPaddle(Ball &b, Paddle &paddle, int newDirectionY)
{
    float hitOffset = (b.position.x - paddle.x) / (paddle.width / 2.0f);  // -1 (left) .. +1 (right)
    hitOffset = ClampValue(hitOffset, -1.0f, 1.0f);
    float angle = hitOffset * MAX_BOUNCE_ANGLE;

    b.speed += BALL_SPEED_STEP * speedLevel;
    if (b.speed > BALL_MAX_SPEED * speedLevel) b.speed = BALL_MAX_SPEED * speedLevel;

    // cos(60 deg) = 0.5, so the ball always keeps at least half its speed
    // vertically - it can never get stuck moving only sideways.
    b.velocity.x = b.speed * sinf(angle);
    b.velocity.y = newDirectionY * b.speed * cosf(angle);

    // Move the ball outside the paddle so it cannot collide twice
    if (newDirectionY < 0) b.position.y = paddle.y - BALL_RADIUS;
    else                   b.position.y = paddle.y + paddle.height + BALL_RADIUS;

    paddle.flash = 1.0f;
    rallyHits++;
    if (rallyHits > longestRally) longestRally = rallyHits;
    SpawnParticles(b.position, 14, paddle.color, 220.0f, (float)newDirectionY);
    PlayGameSound(SOUND_PADDLE);
}

// Moves the ball for one frame using small sub-steps so a fast ball can
// never "tunnel" through a paddle. Returns +1 if the ball left through the
// top (human scores), -1 if it left through the bottom (AI scores), else 0.
int UpdateBall(Ball &b, Paddle &topPaddle, Paddle &bottomPaddle, float dt)
{
    float moveDistance = b.speed * dt;
    int steps = (int)ceilf(moveDistance / (BALL_RADIUS * 0.5f));   // max 4 px per step
    if (steps < 1) steps = 1;
    float stepTime = dt / steps;

    for (int step = 0; step < steps; step++) {
        b.position.x += b.velocity.x * stepTime;
        b.position.y += b.velocity.y * stepTime;

        // Side walls: mirror the position back inside and flip horizontal velocity
        float minX = ARENA_LEFT + BALL_RADIUS;
        float maxX = ARENA_RIGHT - BALL_RADIUS;
        if (b.position.x < minX) {
            b.position.x = 2.0f * minX - b.position.x;
            b.velocity.x = fabsf(b.velocity.x);
            PlayGameSound(SOUND_WALL);
        } else if (b.position.x > maxX) {
            b.position.x = 2.0f * maxX - b.position.x;
            b.velocity.x = -fabsf(b.velocity.x);
            PlayGameSound(SOUND_WALL);
        }

        // Paddles: only bounce if the ball is moving TOWARDS the paddle and
        // has not already passed its middle line (prevents stuck/double hits)
        bool movingDown = b.velocity.y > 0.0f;
        if (movingDown && b.position.y < bottomPaddle.y + bottomPaddle.height / 2.0f
            && BallTouchesPaddle(b, bottomPaddle)) {
            BounceOffPaddle(b, bottomPaddle, -1);
        } else if (!movingDown && b.position.y > topPaddle.y + topPaddle.height / 2.0f
                   && BallTouchesPaddle(b, topPaddle)) {
            BounceOffPaddle(b, topPaddle, 1);
        }

        // Scoring: the ball crossed the top or bottom boundary
        if (b.position.y < ARENA_TOP) return 1;
        if (b.position.y > ARENA_BOTTOM) return -1;
    }
    return 0;
}

// ---------------------------------------------------------------------
// 9. ARTIFICIAL INTELLIGENCE (rule-based, predictive interception)
// ---------------------------------------------------------------------

// Predicts the ball's x position when it reaches the height targetY.
// It follows the straight-line path and reflects it off the side walls,
// up to maxBounces times. If more bounces would be needed, the AI simply
// assumes the ball keeps going straight (that is its "limited vision").
float PredictBallX(Vector2 position, Vector2 velocity, float targetY, int maxBounces)
{
    if (velocity.y == 0.0f) return position.x;
    float timeToTarget = (targetY - position.y) / velocity.y;   // time = distance / speed
    if (timeToTarget <= 0.0f) return position.x;                // ball is moving away

    float minX = ARENA_LEFT + BALL_RADIUS;
    float maxX = ARENA_RIGHT - BALL_RADIUS;
    float x = ClampValue(position.x, minX, maxX);
    float vx = velocity.x;
    float timeLeft = timeToTarget;
    int bounces = 0;

    while (timeLeft > 0.0f && vx != 0.0f) {
        float wallX = (vx > 0.0f) ? maxX : minX;          // the wall the ball is heading to
        float timeToWall = (wallX - x) / vx;

        if (timeToWall >= timeLeft || bounces >= maxBounces) {
            x += vx * timeLeft;                           // reaches target before the wall
            timeLeft = 0.0f;
        } else {
            x = wallX;                                    // travel to the wall...
            vx = -vx;                                     // ...and reflect
            timeLeft -= timeToWall;
            bounces++;
        }
    }
    return ClampValue(x, minX, maxX);
}

// Decides where an AI paddle should go and moves it there at limited speed.
// isTopPaddle: true for the computer opponent, false for the menu demo paddle.
void UpdateAIPaddle(Paddle &paddle, AIBrain &brain, const Difficulty &level,
                    const Ball &b, bool isTopPaddle, float opponentX, float dt)
{
    // Step 1: is the ball travelling towards this paddle?
    bool incoming = isTopPaddle ? (b.velocity.y < 0.0f) : (b.velocity.y > 0.0f);

    // Step 2: a NEW shot is coming -> start the reaction delay and choose
    // this shot's error once (so the paddle doesn't jitter every frame)
    if (incoming && !brain.ballWasIncoming) {
        brain.reactionTimer = level.reactionTime;
        brain.aimError = RandomFloat(-level.maxAimError, level.maxAimError);
        if (rand() % 100 < level.mistakeChance) brain.aimError *= 2.5f;   // occasional misjudgement

        // Hard AI hits the ball off-centre to send it away from the human
        brain.strikeOffset = 0.0f;
        if (level.aimsAway) {
            float offset = paddle.width * 0.25f;
            brain.strikeOffset = (opponentX < ARENA_CENTER_X) ? -offset : offset;
        }
    }
    brain.ballWasIncoming = incoming;

    // Step 3: choose a target position
    if (brain.reactionTimer > 0.0f) {
        brain.reactionTimer -= dt;                         // still reacting: keep old target
    } else if (incoming) {
        float contactY = isTopPaddle ? paddle.y + paddle.height + BALL_RADIUS
                                     : paddle.y - BALL_RADIUS;
        float predictedX = PredictBallX(b.position, b.velocity, contactY, level.maxWallBounces);
        brain.targetX = predictedX + brain.aimError + brain.strikeOffset;
    } else {
        // Ball moving away: return to a defensive spot near the centre,
        // leaning slightly towards the ball's side
        brain.targetX = ARENA_CENTER_X + (b.position.x - ARENA_CENTER_X) * 0.25f;
    }

    // Step 4: move towards the target, never faster than the speed limit
    // (no teleporting: at most paddleSpeed * dt pixels per frame)
    float distance = brain.targetX - paddle.x;
    float maxStep = level.paddleSpeed * speedLevel * dt;   // AI speeds up with the match too
    MovePaddle(paddle, ClampValue(distance, -maxStep, maxStep));
}

// ---------------------------------------------------------------------
// 10. MATCH AND STATE MANAGEMENT
// ---------------------------------------------------------------------
void ResetBrain(AIBrain &brain)
{
    brain.targetX = ARENA_CENTER_X;
    brain.reactionTimer = 0.0f;
    brain.aimError = 0.0f;
    brain.strikeOffset = 0.0f;
    brain.ballWasIncoming = false;
}

void ResetPaddles()
{
    playerPaddle   = { ARENA_CENTER_X, PLAYER_PADDLE_Y,   PADDLE_WIDTH, PADDLE_HEIGHT, 0.0f, COLOR_HUMAN };
    computerPaddle = { ARENA_CENTER_X, COMPUTER_PADDLE_Y, PADDLE_WIDTH, PADDLE_HEIGHT, 0.0f, COLOR_MACHINE };
    ResetBrain(computerBrain);
    ResetBrain(demoBrain);
}

void ChangeState(GameState newState)
{
    gameState = newState;
    transitionAlpha = 1.0f;     // start a fade-in for the new screen
}

void StartMatch()
{
    playerScore = 0;
    computerScore = 0;
    rallyHits = 0;
    longestRally = 0;
    serveDirection = 1;                 // first serve goes to the human
    serveTimer = SERVE_DELAY;
    shakeTimer = 0.0f;
    scorePulse[0] = scorePulse[1] = 0.0f;
    speedLevel = 1.0f;                  // every match starts at normal speed
    playTime = 0.0f;
    speedUpFlash = 0.0f;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
    ResetPaddles();
    ResetBall();
    ChangeState(STATE_PLAYING);
}

void GoToMenu()
{
    speedLevel = 1.0f;                  // the menu demo always runs at normal speed
    speedUpFlash = 0.0f;
    ResetPaddles();
    ResetBall();
    LaunchBall(1);                      // the menu shows an AI-vs-AI demo rally
    ChangeState(STATE_MENU);
}

void HandlePointScored(int result)
{
    Vector2 burstPoint = { ball.position.x, (result > 0) ? ARENA_TOP : ARENA_BOTTOM };
    shakeTimer = 0.25f;

    if (result > 0) {
        playerScore++;
        scorePulse[0] = 1.0f;
        SpawnParticles(burstPoint, 50, COLOR_HUMAN, 380.0f, 1.0f);
        PlayGameSound(SOUND_SCORE);
        serveDirection = -1;            // the side that conceded receives the serve
    } else {
        computerScore++;
        scorePulse[1] = 1.0f;
        SpawnParticles(burstPoint, 50, COLOR_MACHINE, 380.0f, -1.0f);
        PlayGameSound(SOUND_LOSE);
        serveDirection = 1;
    }

    if (playerScore >= WINNING_SCORE) {
        PlayGameSound(SOUND_WIN);
        ChangeState(STATE_VICTORY);
    } else if (computerScore >= WINNING_SCORE) {
        ChangeState(STATE_DEFEAT);
    } else {
        serveTimer = SERVE_DELAY;
    }
    ResetBall();
}

// Speed ramp: every SPEEDUP_INTERVAL seconds of play the game gets SPEEDUP_STEP faster.
// A ball already in flight is sped up at once (same direction, larger speed).
void UpdateSpeedLevel(float dt)
{
    playTime += dt;
    int speedUps = (int)(playTime / SPEEDUP_INTERVAL);
    float newLevel = 1.0f + speedUps * SPEEDUP_STEP;
    if (newLevel > MAX_SPEED_LEVEL) newLevel = MAX_SPEED_LEVEL;

    if (newLevel > speedLevel) {
        float factor = newLevel / speedLevel;
        ball.speed *= factor;
        ball.velocity.x *= factor;
        ball.velocity.y *= factor;
        speedLevel = newLevel;
        speedUpFlash = 1.0f;
        PlayGameSound(SOUND_WALL);
    }
}

// One frame of an active match. playerDirection is -1 (left), 0 or +1 (right).
void UpdateMatch(float playerDirection, float dt)
{
    MovePaddle(playerPaddle, playerDirection * PLAYER_SPEED * speedLevel * dt);   // dt = frame-rate independent
    UpdateAIPaddle(computerPaddle, computerBrain, DIFFICULTIES[difficultyIndex],
                   ball, true, playerPaddle.x, dt);

    if (serveTimer > 0.0f) {                    // countdown before the serve
        serveTimer -= dt;
        if (serveTimer <= 0.0f) LaunchBall(serveDirection);
        return;
    }

    UpdateSpeedLevel(dt);                       // only counts time while the ball is in play
    int result = UpdateBall(ball, computerPaddle, playerPaddle, dt);
    if (result != 0) HandlePointScored(result);
}

// The menu background: two AIs play each other forever
void UpdateDemo(float dt)
{
    UpdateAIPaddle(computerPaddle, computerBrain, DIFFICULTIES[2], ball, true, playerPaddle.x, dt);
    UpdateAIPaddle(playerPaddle, demoBrain, DIFFICULTIES[1], ball, false, computerPaddle.x, dt);
    int result = UpdateBall(ball, computerPaddle, playerPaddle, dt);
    if (result != 0) {
        ResetBall();
        LaunchBall(-result);
    }
}

void UpdateTrail()
{
    // Shift every old position one place back, newest goes to index 0
    for (int i = TRAIL_LENGTH - 1; i > 0; i--) ball.trail[i] = ball.trail[i - 1];
    ball.trail[0] = ball.position;
}

// Where the player is pointing: the first finger on a touch screen, otherwise the mouse
Vector2 PointerPosition()
{
    if (GetTouchPointCount() > 0) return GetTouchPosition(0);
    return GetMousePosition();
}

// True on the frame a mouse click or a finger tap lands inside rect
bool ButtonClicked(Rectangle rect)
{
    bool pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || touchTapped;
    return pressed && CheckCollisionPointRec(PointerPosition(), rect);
}

// Touch / mouse-drag control: the human paddle follows the finger almost
// instantly (up to TOUCH_FOLLOW_SPEED), so it feels attached to the finger.
void FollowPointer(float dt)
{
    bool held = (GetTouchPointCount() > 0) || IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (!held) return;
    Vector2 pointer = PointerPosition();
    if (pointer.y < ARENA_TOP) return;                 // finger is on the top bar (pause button)
    float distance = pointer.x - playerPaddle.x;
    float maxStep = TOUCH_FOLLOW_SPEED * dt;
    MovePaddle(playerPaddle, ClampValue(distance, -maxStep, maxStep));   // never overshoots the finger
}

// Reads the keyboard/mouse and changes the game state
void UpdateFrame()
{
    float dt = GetFrameTime();
    if (dt > MAX_FRAME_TIME) dt = MAX_FRAME_TIME;
    gameTime += dt;

    // Auto-pause when the tab is hidden or the game loses focus
    bool focused = IsWindowFocused() && !IsWindowHidden();
    if (!focused && windowWasFocused && gameState == STATE_PLAYING) ChangeState(STATE_PAUSED);
    windowWasFocused = focused;

    // Touch: detect the frame a finger lands (a tap)
    bool touchDown = GetTouchPointCount() > 0;
    touchTapped = touchDown && !touchWasDown;
    touchWasDown = touchDown;
    if (touchDown) usingTouch = true;

    if (IsKeyPressed(KEY_M)) soundMuted = !soundMuted;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || touchTapped)
        EnsureAudio();

    // Difficulty can be changed between matches (menu, victory, defeat)
    bool betweenMatches = (gameState == STATE_MENU || gameState == STATE_VICTORY || gameState == STATE_DEFEAT);
    if (betweenMatches) {
        if (IsKeyPressed(KEY_ONE))   difficultyIndex = 0;
        if (IsKeyPressed(KEY_TWO))   difficultyIndex = 1;
        if (IsKeyPressed(KEY_THREE)) difficultyIndex = 2;
    }

    if (gameState == STATE_MENU) {
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
            difficultyIndex = (difficultyIndex + DIFFICULTY_COUNT - 1) % DIFFICULTY_COUNT;
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
            difficultyIndex = (difficultyIndex + 1) % DIFFICULTY_COUNT;
        for (int i = 0; i < DIFFICULTY_COUNT; i++) {
            if (ButtonClicked(DifficultyButtonRect(i))) difficultyIndex = i;
        }
        UpdateDemo(dt);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)
            || ButtonClicked(PLAY_BUTTON)) StartMatch();
    }
    else if (gameState == STATE_PLAYING) {
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || ButtonClicked(PAUSE_BUTTON)) ChangeState(STATE_PAUSED);
        else if (IsKeyPressed(KEY_R)) StartMatch();
        else {
            float direction = 0.0f;
            if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))  direction -= 1.0f;
            if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) direction += 1.0f;
            if (direction == 0.0f) FollowPointer(dt);   // no keys held: finger / mouse drag
            UpdateMatch(direction, dt);
        }
    }
    else if (gameState == STATE_PAUSED) {
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ENTER) || ButtonClicked(OverlayButtonRect(0)))
            ChangeState(STATE_PLAYING);
        else if (IsKeyPressed(KEY_R) || ButtonClicked(OverlayButtonRect(1))) StartMatch();
        else if (IsKeyPressed(KEY_ESCAPE) || ButtonClicked(OverlayButtonRect(2))) GoToMenu();
    }
    else {   // STATE_VICTORY or STATE_DEFEAT
        if (gameState == STATE_VICTORY && GetRandomValue(0, 5) == 0) {   // confetti
            Color confetti = (GetRandomValue(0, 1) == 0) ? COLOR_HUMAN : DIFFICULTIES[difficultyIndex].color;
            SpawnParticles({ RandomFloat(ARENA_LEFT, ARENA_RIGHT), ARENA_TOP + 10.0f }, 3, confetti, 160.0f, 1.0f);
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R) || ButtonClicked(OverlayButtonRect(0))) StartMatch();
        else if (IsKeyPressed(KEY_ESCAPE) || ButtonClicked(OverlayButtonRect(1))) GoToMenu();
    }

    // Visual timers fade out over time
    if (gameState != STATE_PAUSED) {
        UpdateTrail();
        UpdateParticles(dt);
        playerPaddle.flash   = ClampValue(playerPaddle.flash - dt * 4.0f, 0.0f, 1.0f);
        computerPaddle.flash = ClampValue(computerPaddle.flash - dt * 4.0f, 0.0f, 1.0f);
        shakeTimer = ClampValue(shakeTimer - dt, 0.0f, 1.0f);
        scorePulse[0] = ClampValue(scorePulse[0] - dt * 2.0f, 0.0f, 1.0f);
        scorePulse[1] = ClampValue(scorePulse[1] - dt * 2.0f, 0.0f, 1.0f);
        speedUpFlash  = ClampValue(speedUpFlash - dt * 0.8f, 0.0f, 1.0f);
    }
    transitionAlpha = ClampValue(transitionAlpha - dt * 3.0f, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------
// 11. DRAWING
// ---------------------------------------------------------------------
void DrawCenteredText(const char *text, float centerX, float y, int fontSize, Color color)
{
    int width = MeasureText(text, fontSize);
    DrawText(text, (int)(centerX - width / 2.0f), (int)y, fontSize, color);
}

// Text with a soft neon glow: the same text drawn faintly around itself
void DrawGlowText(const char *text, float centerX, float y, int fontSize, Color color)
{
    BeginBlendMode(BLEND_ADDITIVE);
    for (int dx = -2; dx <= 2; dx += 2) {          // nested loops: 3 x 3 offsets
        for (int dy = -2; dy <= 2; dy += 2) {
            DrawCenteredText(text, centerX + dx, y + dy, fontSize, Fade(color, 0.18f));
        }
    }
    EndBlendMode();
    DrawCenteredText(text, centerX, y, fontSize, color);
}

void DrawBackground()
{
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BACKGROUND, COLOR_PANEL);

    // Dot grid (nested loops). Dots near the ball glow brighter.
    const float spacing = 32.0f;
    for (float y = ARENA_TOP + 16.0f; y < ARENA_BOTTOM; y += spacing) {
        for (float x = ARENA_LEFT + 20.0f; x < ARENA_RIGHT; x += spacing) {
            float dx = x - ball.position.x;
            float dy = y - ball.position.y;
            float distance = sqrtf(dx * dx + dy * dy);
            float glow = ClampValue(1.0f - distance / 160.0f, 0.0f, 1.0f);
            Color dotColor = (y < ARENA_CENTER_Y) ? COLOR_MACHINE : COLOR_HUMAN;
            DrawCircleV({ x, y }, 1.2f + glow * 1.5f, Fade(dotColor, 0.10f + glow * 0.45f));
        }
    }
}

void DrawArena()
{
    // Coloured light from each side of the field
    DrawRectangleGradientV((int)ARENA_LEFT, (int)ARENA_TOP, (int)(ARENA_RIGHT - ARENA_LEFT), 140,
                           Fade(COLOR_MACHINE, 0.10f), Fade(COLOR_MACHINE, 0.0f));
    DrawRectangleGradientV((int)ARENA_LEFT, (int)ARENA_BOTTOM - 140, (int)(ARENA_RIGHT - ARENA_LEFT), 140,
                           Fade(COLOR_HUMAN, 0.0f), Fade(COLOR_HUMAN, 0.10f));

    // Dashed centre line
    for (float x = ARENA_LEFT + 8.0f; x < ARENA_RIGHT - 8.0f; x += 24.0f) {
        DrawRectangle((int)x, (int)ARENA_CENTER_Y - 1, 12, 3, Fade(COLOR_TEXT, 0.18f));
    }
    DrawCircleLinesV({ ARENA_CENTER_X, ARENA_CENTER_Y }, 46.0f, Fade(COLOR_TEXT, 0.12f));

    // Big faint scores in each half
    float pulseHuman = 1.0f + scorePulse[0] * 0.35f;
    float pulseMachine = 1.0f + scorePulse[1] * 0.35f;
    DrawCenteredText(TextFormat("%d", computerScore), ARENA_CENTER_X, ARENA_CENTER_Y - 150 - 25 * (pulseMachine - 1),
                     (int)(100 * pulseMachine), Fade(COLOR_MACHINE, 0.10f + scorePulse[1] * 0.5f));
    DrawCenteredText(TextFormat("%d", playerScore), ARENA_CENTER_X, ARENA_CENTER_Y + 60 - 25 * (pulseHuman - 1),
                     (int)(100 * pulseHuman), Fade(COLOR_HUMAN, 0.10f + scorePulse[0] * 0.5f));

    // Glowing border: the human half is cyan, the machine half is red
    Rectangle topHalf = { ARENA_LEFT, ARENA_TOP, ARENA_RIGHT - ARENA_LEFT, ARENA_CENTER_Y - ARENA_TOP };
    Rectangle bottomHalf = { ARENA_LEFT, ARENA_CENTER_Y, ARENA_RIGHT - ARENA_LEFT, ARENA_BOTTOM - ARENA_CENTER_Y };
    DrawRectangleLinesEx(topHalf, 2.0f, Fade(COLOR_MACHINE, 0.55f));
    DrawRectangleLinesEx(bottomHalf, 2.0f, Fade(COLOR_HUMAN, 0.55f));
}

void DrawPaddle(const Paddle &paddle)
{
    Rectangle rect = GetPaddleRect(paddle);
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 1; i <= 4; i++) {                    // glow layers, larger and fainter
        float grow = i * 4.0f + paddle.flash * 6.0f;
        Rectangle glow = { rect.x - grow, rect.y - grow, rect.width + 2 * grow, rect.height + 2 * grow };
        DrawRectangleRounded(glow, 1.0f, 8, Fade(paddle.color, 0.07f + paddle.flash * 0.05f));
    }
    EndBlendMode();
    DrawRectangleRounded(rect, 1.0f, 8, paddle.color);
    Rectangle core = { rect.x + 6, rect.y + 4, rect.width - 12, rect.height - 8 };
    DrawRectangleRounded(core, 1.0f, 8, Fade(WHITE, 0.35f + paddle.flash * 0.6f));
}

void DrawBall()
{
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = TRAIL_LENGTH - 1; i > 0; i--) {     // trail: older = smaller and fainter
        float fade = 1.0f - (float)i / TRAIL_LENGTH;
        Color trailColor = (ball.velocity.y < 0.0f) ? COLOR_HUMAN : COLOR_MACHINE;
        DrawCircleV(ball.trail[i], BALL_RADIUS * (0.35f + 0.6f * fade), Fade(trailColor, 0.35f * fade));
    }
    DrawCircleGradient(ball.position, BALL_RADIUS * 3.2f, Fade(COLOR_BALL, 0.35f), Fade(COLOR_BALL, 0.0f));
    EndBlendMode();
    DrawCircleV(ball.position, BALL_RADIUS, COLOR_BALL);
}

void DrawParticles()
{
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        float alpha = particles[i].life / particles[i].maxLife;
        DrawCircleV(particles[i].position, particles[i].size, Fade(particles[i].color, alpha));
    }
    EndBlendMode();
}

void DrawScorePips(int score, float startX, float direction, Color color)
{
    for (int i = 0; i < WINNING_SCORE; i++) {
        Vector2 center = { startX + direction * i * 16.0f, 52.0f };
        if (i < score) DrawCircleV(center, 5.0f, color);
        else           DrawCircleLinesV(center, 5.0f, Fade(color, 0.5f));
    }
}

void DrawHUD()
{
    const Difficulty &level = DIFFICULTIES[difficultyIndex];
    DrawRectangle(0, 0, SCREEN_WIDTH, (int)ARENA_TOP - 8, Fade(BLACK, 0.35f));

    DrawText("HUMAN", 28, 12, 10, COLOR_HUMAN);
    DrawText(TextFormat("%d", playerScore), 28, 24, 20, COLOR_TEXT);
    DrawScorePips(playerScore, 34.0f, 1.0f, COLOR_HUMAN);

    int machineWidth = MeasureText("MACHINE", 10);
    DrawText("MACHINE", SCREEN_WIDTH - 28 - machineWidth, 12, 10, COLOR_MACHINE);
    int scoreWidth = MeasureText(TextFormat("%d", computerScore), 20);
    DrawText(TextFormat("%d", computerScore), SCREEN_WIDTH - 28 - scoreWidth, 24, 20, COLOR_TEXT);
    DrawScorePips(computerScore, SCREEN_WIDTH - 34.0f, -1.0f, COLOR_MACHINE);

    DrawCenteredText(level.name, SCREEN_WIDTH / 2.0f, 14, 20, level.color);
    DrawCenteredText(TextFormat("RALLY %d   BEST %d   SPEED x%.2f", rallyHits, longestRally, speedLevel),
                     SCREEN_WIDTH / 2.0f, 40, 10, COLOR_DIM_TEXT);

    // Pause button (two bars), needed on phones that have no P key
    bool hovered = CheckCollisionPointRec(GetMousePosition(), PAUSE_BUTTON);
    DrawRectangleRoundedLinesEx(PAUSE_BUTTON, 0.35f, 8, 2.0f, Fade(COLOR_TEXT, hovered ? 0.9f : 0.45f));
    DrawRectangle((int)PAUSE_BUTTON.x + 17, (int)PAUSE_BUTTON.y + 11, 5, 18, COLOR_TEXT);
    DrawRectangle((int)PAUSE_BUTTON.x + 26, (int)PAUSE_BUTTON.y + 11, 5, 18, COLOR_TEXT);

    const char *hint = usingTouch ? "Drag your finger left / right to move   tap II to pause"
                                  : "A/D or ARROWS move   P pause   R restart   M mute   ESC menu";
    DrawCenteredText(hint, SCREEN_WIDTH / 2.0f, ARENA_BOTTOM + 8, 10, Fade(COLOR_DIM_TEXT, 0.8f));
}

void DrawButton(Rectangle rect, const char *label, Color accent, bool highlighted)
{
    bool hovered = CheckCollisionPointRec(GetMousePosition(), rect);
    float strength = highlighted ? 1.0f : (hovered ? 0.7f : 0.35f);
    DrawRectangleRounded(rect, 0.35f, 8, Fade(accent, 0.10f + 0.15f * strength));
    DrawRectangleRoundedLinesEx(rect, 0.35f, 8, 2.0f, Fade(accent, strength));
    DrawCenteredText(label, rect.x + rect.width / 2.0f, rect.y + rect.height / 2.0f - 10, 20,
                     highlighted ? WHITE : Fade(COLOR_TEXT, 0.6f + 0.4f * strength));
}

void DrawMenu()
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(COLOR_BACKGROUND, 0.72f));

    float bob = sinf(gameTime * 2.0f) * 4.0f;          // gentle floating title
    DrawGlowText("PONG", SCREEN_WIDTH / 2.0f, 150 + bob, 100, COLOR_TEXT);
    DrawGlowText("HUMAN", SCREEN_WIDTH / 2.0f - 92, 270, 30, COLOR_HUMAN);
    DrawCenteredText("VS", SCREEN_WIDTH / 2.0f, 274, 20, COLOR_DIM_TEXT);
    DrawGlowText("MACHINE", SCREEN_WIDTH / 2.0f + 108, 270, 30, COLOR_MACHINE);
    DrawCenteredText(TextFormat("First to %d points wins", WINNING_SCORE), SCREEN_WIDTH / 2.0f, 330, 20, COLOR_DIM_TEXT);

    DrawCenteredText("SELECT DIFFICULTY", SCREEN_WIDTH / 2.0f, 450, 10, COLOR_DIM_TEXT);
    for (int i = 0; i < DIFFICULTY_COUNT; i++) {
        DrawButton(DifficultyButtonRect(i), TextFormat("%d  %s", i + 1, DIFFICULTIES[i].name),
                   DIFFICULTIES[i].color, i == difficultyIndex);
    }

    float pulse = 0.5f + 0.5f * sinf(gameTime * 4.0f);
    DrawButton(PLAY_BUTTON, "PLAY", COLOR_HUMAN, pulse > 0.5f);
    DrawCenteredText("Press ENTER or tap PLAY", SCREEN_WIDTH / 2.0f, 630, 10, Fade(COLOR_TEXT, 0.4f + 0.6f * pulse));

    DrawCenteredText("CONTROLS", SCREEN_WIDTH / 2.0f, 672, 10, COLOR_DIM_TEXT);
    DrawCenteredText("A / D  or  LEFT / RIGHT : move paddle", SCREEN_WIDTH / 2.0f, 690, 10, COLOR_TEXT);
    DrawCenteredText("1 2 3 : difficulty    P : pause    R : restart", SCREEN_WIDTH / 2.0f, 708, 10, COLOR_TEXT);
    DrawCenteredText("ESC : menu    M : mute sound", SCREEN_WIDTH / 2.0f, 726, 10, COLOR_TEXT);
    DrawCenteredText("TOUCH : drag left / right to move    tap II to pause", SCREEN_WIDTH / 2.0f, 744, 10, COLOR_HUMAN);
}

void DrawOverlay(const char *title, Color titleColor, const char *subtitle,
                 const char *buttonLabels[], int buttonCount, Color accent)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(COLOR_BACKGROUND, 0.78f));
    DrawGlowText(title, SCREEN_WIDTH / 2.0f, 250, 60, titleColor);
    DrawCenteredText(subtitle, SCREEN_WIDTH / 2.0f, 330, 20, COLOR_TEXT);
    for (int i = 0; i < buttonCount; i++) {
        DrawButton(OverlayButtonRect(i), buttonLabels[i], accent, false);
    }
}

void DrawFrame()
{
    BeginDrawing();
    ClearBackground(COLOR_BACKGROUND);
    DrawBackground();

    // Screen shake: offset the camera by a small random amount
    Camera2D camera = {};
    camera.zoom = 1.0f;
    if (shakeTimer > 0.0f) {
        camera.offset = { RandomFloat(-6.0f, 6.0f) * shakeTimer * 4.0f, RandomFloat(-6.0f, 6.0f) * shakeTimer * 4.0f };
    }
    BeginMode2D(camera);
    DrawArena();
    DrawPaddle(computerPaddle);
    DrawPaddle(playerPaddle);
    DrawBall();
    DrawParticles();
    EndMode2D();

    const Difficulty &level = DIFFICULTIES[difficultyIndex];

    if (gameState == STATE_MENU) {
        DrawMenu();
    } else {
        DrawHUD();
        if (gameState == STATE_PLAYING && serveTimer > 0.0f) {
            int count = (int)ceilf(serveTimer / (SERVE_DELAY / 3.0f));   // 3, 2, 1
            float phase = serveTimer - (count - 1) * (SERVE_DELAY / 3.0f);
            int size = 40 + (int)(phase * 40.0f);
            DrawGlowText(TextFormat("%d", count), ARENA_CENTER_X, ARENA_CENTER_Y - 110.0f - size / 2.0f, size,
                         (serveDirection > 0) ? COLOR_HUMAN : COLOR_MACHINE);
        }
        if (gameState == STATE_PLAYING && speedUpFlash > 0.0f) {
            DrawGlowText(speedLevel >= MAX_SPEED_LEVEL ? "MAX SPEED!" : "SPEED UP!", ARENA_CENTER_X,
                         ARENA_CENTER_Y + 110.0f, 30, Fade(COLOR_TEXT, speedUpFlash));
        }
        if (gameState == STATE_PAUSED) {
            const char *labels[] = { "RESUME", "RESTART", "MAIN MENU" };
            DrawOverlay("PAUSED", COLOR_TEXT, usingTouch ? "Tap a button" : "P resume   R restart   ESC menu",
                        labels, 3, COLOR_HUMAN);
        } else if (gameState == STATE_VICTORY) {
            const char *labels[] = { "PLAY AGAIN", "MAIN MENU" };
            DrawOverlay("VICTORY!", COLOR_HUMAN, TextFormat("Final score   YOU %d  -  %d CPU", playerScore, computerScore),
                        labels, 2, COLOR_HUMAN);
            DrawCenteredText(TextFormat("You beat the %s machine   -   longest rally %d", level.name, longestRally),
                             SCREEN_WIDTH / 2.0f, 380, 10, COLOR_DIM_TEXT);
        } else if (gameState == STATE_DEFEAT) {
            const char *labels[] = { "RETRY", "MAIN MENU" };
            DrawOverlay("DEFEAT", COLOR_MACHINE, TextFormat("Final score   YOU %d  -  %d CPU", playerScore, computerScore),
                        labels, 2, COLOR_MACHINE);
            DrawCenteredText(TextFormat("The %s machine wins   -   longest rally %d", level.name, longestRally),
                             SCREEN_WIDTH / 2.0f, 380, 10, COLOR_DIM_TEXT);
        }
        if (gameState == STATE_VICTORY || gameState == STATE_DEFEAT) {
            if (!usingTouch)
                DrawCenteredText("1 2 3 change difficulty   ENTER replay   ESC menu", SCREEN_WIDTH / 2.0f, 590, 10, COLOR_DIM_TEXT);
        }
    }
    if (soundMuted) DrawText("MUTED", SCREEN_WIDTH - 60, ARENA_BOTTOM + 8, 10, COLOR_DIM_TEXT);

    // Fade-in when the screen changes
    if (transitionAlpha > 0.0f) DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(COLOR_BACKGROUND, transitionAlpha));
    EndDrawing();
}

// Called once per frame (by the while loop on desktop, by the browser on the web)
void UpdateDrawFrame()
{
    UpdateFrame();
    DrawFrame();
}

// ---------------------------------------------------------------------
// 12. PROGRAM ENTRY POINT
// ---------------------------------------------------------------------
#ifndef PONG_NO_MAIN   // the automated tests provide their own main()
int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "PONG: Human vs Machine");
    SetExitKey(KEY_NULL);            // ESC is used for the menu, not to quit
    srand((unsigned int)time(NULL));
    GoToMenu();

#if defined(__EMSCRIPTEN__)
    // Browsers cannot run an endless while loop; instead the browser calls
    // UpdateDrawFrame once per screen refresh (requestAnimationFrame).
    emscripten_set_main_loop(UpdateDrawFrame, 0, 1);
#else
    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        UpdateDrawFrame();
    }
    if (audioReady) {
        for (int i = 0; i < SOUND_COUNT; i++) UnloadSound(sounds[i]);
        CloseAudioDevice();
    }
    CloseWindow();
#endif
    return 0;
}
#endif
