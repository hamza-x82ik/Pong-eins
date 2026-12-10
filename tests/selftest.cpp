// =====================================================================
//  Automated logic tests for PONG: Human vs Machine
//  Compiled by GitHub Actions with Emscripten and run with Node.js
//  (no window is opened - only physics and AI functions are tested).
//  The build stops and nothing is deployed if any check fails.
// =====================================================================
#define PONG_NO_MAIN
#include "../src/pong.cpp"
#include <cstdio>

int checksRun = 0;
int checksFailed = 0;

void Check(bool condition, const char *description)
{
    checksRun++;
    if (!condition) {
        checksFailed++;
        printf("  FAIL: %s\n", description);
    }
}

// Brute-force reference: move the ball in tiny steps (double precision)
// until it reaches targetY, reflecting off the side walls.
float SimulateLandingX(Vector2 position, Vector2 velocity, float targetY)
{
    const double stepTime = 0.00005;
    double x = position.x, y = position.y, vx = velocity.x, vy = velocity.y;
    double minX = ARENA_LEFT + BALL_RADIUS, maxX = ARENA_RIGHT - BALL_RADIUS;
    while ((vy < 0.0 && y > targetY) || (vy > 0.0 && y < targetY)) {
        x += vx * stepTime;
        y += vy * stepTime;
        if (x < minX) { x = 2.0 * minX - x; vx = -vx; }
        if (x > maxX) { x = 2.0 * maxX - x; vx = -vx; }
    }
    return (float)x;
}

void TestPrediction()
{
    printf("[1] AI trajectory prediction\n");
    // Straight line: x = 300 + 100 * (200 / 300) = 366.67
    float x = PredictBallX({ 300.0f, 400.0f }, { 100.0f, -300.0f }, 200.0f, 8);
    Check(fabsf(x - 366.67f) < 0.1f, "straight-line prediction is exact");

    // Ball moving away from the target -> returns current x
    Check(PredictBallX({ 250.0f, 400.0f }, { 50.0f, 300.0f }, 100.0f, 8) == 250.0f, "ball moving away returns current x");

    // Random shots with many wall reflections vs brute-force simulation
    int maxErrorCases = 0;
    for (int i = 0; i < 300; i++) {
        Vector2 pos = { RandomFloat(ARENA_LEFT + 10, ARENA_RIGHT - 10), RandomFloat(400.0f, 700.0f) };
        float angle = RandomFloat(-70.0f, 70.0f) * DEG2RAD;
        float speed = RandomFloat(300.0f, BALL_MAX_SPEED);
        Vector2 vel = { speed * sinf(angle), -speed * cosf(angle) };
        float predicted = PredictBallX(pos, vel, 124.0f, 50);
        float actual = SimulateLandingX(pos, vel, 124.0f);
        if (fabsf(predicted - actual) > 1.0f) maxErrorCases++;
    }
    Check(maxErrorCases == 0, "prediction matches step simulation within 1 px (300 shots, multiple reflections)");

    // Easy AI (0 bounces) is fooled by a bank shot, Hard AI is not
    Vector2 pos = { 500.0f, 700.0f }, vel = { 500.0f, -300.0f };
    float truth = SimulateLandingX(pos, vel, 124.0f);
    float easyGuess = PredictBallX(pos, vel, 124.0f, DIFFICULTIES[0].maxWallBounces);
    float hardGuess = PredictBallX(pos, vel, 124.0f, DIFFICULTIES[2].maxWallBounces);
    Check(fabsf(hardGuess - truth) < 1.0f, "hard AI predicts a wall bank shot correctly");
    Check(fabsf(easyGuess - truth) > 50.0f, "easy AI misjudges a wall bank shot (limited prediction)");
}

void TestPaddleBounce()
{
    printf("[2] Paddle reflection angles\n");
    Paddle paddle = { 300.0f, PLAYER_PADDLE_Y, PADDLE_WIDTH, PADDLE_HEIGHT, 0.0f, COLOR_HUMAN };
    Ball b = {};

    b.position = { 300.0f, PLAYER_PADDLE_Y - 2.0f }; b.speed = 400.0f; b.velocity = { 0.0f, 400.0f };
    BounceOffPaddle(b, paddle, -1);
    Check(fabsf(b.velocity.x) < 0.01f && b.velocity.y < 0.0f, "centre hit goes straight back up");
    Check(b.position.y <= paddle.y - BALL_RADIUS + 0.01f, "ball is pushed outside the paddle");

    b.position = { 300.0f + PADDLE_WIDTH / 2.0f, PLAYER_PADDLE_Y - 2.0f }; b.speed = 400.0f; b.velocity = { 0.0f, 400.0f };
    BounceOffPaddle(b, paddle, -1);
    float angle = atanf(fabsf(b.velocity.x / b.velocity.y)) / DEG2RAD;
    Check(fabsf(angle - 60.0f) < 0.5f && b.velocity.x > 0.0f, "right-edge hit leaves at 60 degrees to the right");

    b.speed = BALL_MAX_SPEED;
    BounceOffPaddle(b, paddle, -1);
    Check(b.speed <= BALL_MAX_SPEED, "ball speed never exceeds the maximum");
}

// Plays many AI-vs-AI rallies with uneven frame times and checks that the
// physics rules are never broken.
void TestRallyInvariants()
{
    printf("[3] Long rallies, uneven frame times, all difficulties, normal and maximum speed\n");
    int wallEscapes = 0, horizontalOnly = 0, teleports = 0;
    const float speedsToTest[2] = { 1.0f, MAX_SPEED_LEVEL };

    for (int s = 0; s < 2; s++) {
    speedLevel = speedsToTest[s];
    int pointsScored[DIFFICULTY_COUNT] = { 0, 0, 0 };
    int pointsConceded[DIFFICULTY_COUNT] = { 0, 0, 0 };

    for (int level = 0; level < DIFFICULTY_COUNT; level++) {
        ResetPaddles();
        for (int point = 0; point < 60; point++) {
            ResetBall();
            LaunchBall((point % 2 == 0) ? 1 : -1);
            ResetBrain(computerBrain);
            ResetBrain(demoBrain);
            int result = 0;
            for (int frame = 0; frame < 60 * 90 && result == 0; frame++) {
                float dt = (frame % 5 == 0) ? MAX_FRAME_TIME : 1.0f / 60.0f;   // simulate lag spikes
                float topBefore = computerPaddle.x;
                UpdateAIPaddle(computerPaddle, computerBrain, DIFFICULTIES[level], ball, true, playerPaddle.x, dt);
                UpdateAIPaddle(playerPaddle, demoBrain, DIFFICULTIES[1], ball, false, computerPaddle.x, dt);
                if (fabsf(computerPaddle.x - topBefore) > DIFFICULTIES[level].paddleSpeed * speedLevel * dt + 0.01f) teleports++;

                result = UpdateBall(ball, computerPaddle, playerPaddle, dt);
                if (ball.position.x < ARENA_LEFT + BALL_RADIUS - 0.01f || ball.position.x > ARENA_RIGHT - BALL_RADIUS + 0.01f) wallEscapes++;
                if (rallyHits > 0 && fabsf(ball.velocity.y) < ball.speed * 0.49f) horizontalOnly++;
            }
            if (result > 0) pointsConceded[level]++;      // ball passed the top AI
            if (result < 0) pointsScored[level]++;
        }
    }
    for (int level = 0; level < DIFFICULTY_COUNT; level++) {
        printf("  info: speed x%.2f %-6s AI vs MEDIUM demo AI -> %d points won, %d points lost\n",
               speedLevel, DIFFICULTIES[level].name, pointsScored[level], pointsConceded[level]);
    }
    }   // end of speed loop
    speedLevel = 1.0f;

    Check(wallEscapes == 0, "ball never leaves the side walls");
    Check(horizontalOnly == 0, "ball never moves (almost) horizontally after a paddle hit");
    Check(teleports == 0, "AI paddle never moves faster than its speed limit");
}

void TestMatchFlow()
{
    printf("[4] Scoring, serve countdown, victory and defeat\n");
    StartMatch();
    Check(gameState == STATE_PLAYING && playerScore == 0 && computerScore == 0, "new match starts at 0 - 0");
    Check(serveTimer > 0.0f && ball.speed == 0.0f, "ball waits for the serve countdown");
    UpdateMatch(0.0f, SERVE_DELAY + 0.01f);
    Check(ball.speed == BALL_START_SPEED && ball.velocity.y > 0.0f, "first serve launches towards the human");

    for (int i = 0; i < WINNING_SCORE; i++) HandlePointScored(-1);
    Check(gameState == STATE_DEFEAT && computerScore == WINNING_SCORE, "WINNING_SCORE machine points -> defeat screen");

    StartMatch();
    Check(playerScore == 0 && computerScore == 0 && gameState == STATE_PLAYING, "restart resets the score");
    HandlePointScored(1);
    Check(serveDirection == -1 && serveTimer > 0.0f, "after the human scores, the AI receives the next serve");
    for (int i = 1; i < WINNING_SCORE; i++) HandlePointScored(1);
    Check(gameState == STATE_VICTORY && playerScore == WINNING_SCORE, "WINNING_SCORE human points -> victory screen");
}

void TestSpeedRamp()
{
    printf("[5] Speed increases the longer the match lasts\n");
    StartMatch();
    Check(speedLevel == 1.0f, "a new match starts at normal speed");
    UpdateMatch(0.0f, SERVE_DELAY + 0.01f);               // serve the ball
    float startSpeed = ball.speed;

    UpdateSpeedLevel(SPEEDUP_INTERVAL - 0.5f);
    Check(speedLevel == 1.0f, "no speed-up before the interval has passed");
    UpdateSpeedLevel(0.6f);
    Check(fabsf(speedLevel - (1.0f + SPEEDUP_STEP)) < 0.0001f && speedUpFlash == 1.0f,
          "speed level rises after SPEEDUP_INTERVAL seconds of play");
    float expected = startSpeed * (1.0f + SPEEDUP_STEP);
    float actualLength = sqrtf(ball.velocity.x * ball.velocity.x + ball.velocity.y * ball.velocity.y);
    Check(fabsf(ball.speed - expected) < 0.01f && fabsf(actualLength - expected) < 0.01f,
          "the ball already in flight speeds up immediately");

    for (int i = 0; i < 200; i++) UpdateSpeedLevel(1.0f);   // 200 more seconds of play
    Check(fabsf(speedLevel - MAX_SPEED_LEVEL) < 0.0001f, "speed level stops at MAX_SPEED_LEVEL");

    LaunchBall(1);
    Check(fabsf(ball.speed - BALL_START_SPEED * speedLevel) < 0.01f, "serves are faster at a higher speed level");
    Paddle paddle = { 300.0f, PLAYER_PADDLE_Y, PADDLE_WIDTH, PADDLE_HEIGHT, 0.0f, COLOR_HUMAN };
    Ball b = {};
    b.position = { 300.0f, PLAYER_PADDLE_Y - 2.0f }; b.speed = BALL_MAX_SPEED * speedLevel; b.velocity = { 0.0f, b.speed };
    BounceOffPaddle(b, paddle, -1);
    Check(b.speed <= BALL_MAX_SPEED * MAX_SPEED_LEVEL + 0.01f, "ball speed is still capped at the highest level");

    StartMatch();
    Check(speedLevel == 1.0f && playTime == 0.0f, "restarting the match resets the speed");
    GoToMenu();
    Check(speedLevel == 1.0f, "the menu demo runs at normal speed");
}

int main()
{
    srand(2026);   // fixed seed = repeatable test results
    printf("PONG self-test\n");
    TestPrediction();
    TestPaddleBounce();
    TestRallyInvariants();
    TestMatchFlow();
    TestSpeedRamp();
    printf("%d checks run, %d failed\n", checksRun, checksFailed);
    return (checksFailed == 0) ? 0 : 1;
}
