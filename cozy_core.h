#ifndef COZY_CORE_H
#define COZY_CORE_H

#define MAX_PARTICLES     280
#define MAX_WIN_SPANS     64
#define MAX_PILE_X        3840
#define MAX_SNOWBALLS     32
#define MAX_SNOWMAN_PARTS 24

typedef enum {
    MODE_SNOW = 0,
    MODE_RAIN,
    MODE_LEAVES,
    MODE_PETALS,
    MODE_FIREFLIES,
    MODE_EMBERS,
    MODE_CLEAR
} CozyMode;

typedef enum {
    PLACE_OVER = 0,
    PLACE_DESKTOP,
    PLACE_TOP_STRIP
} CozyPlace;

typedef struct {
    float x, y, vx, vy, size, phase, alpha, depth;
    int falling_from_window;
} CozyParticle;

typedef struct {
    int x1, x2, y;
    float snow_h;
} CozySpan;

typedef struct {
    int active;
    float x, y, vx, vy, radius;
} CozySnowball;

typedef struct {
    int active;
    int is_snowman;
    float x, y, vx, vy, radius;
} CozyBody;

typedef struct {
    CozyParticle flakes[MAX_PARTICLES];
    CozySpan spans[MAX_WIN_SPANS];
    int span_count;
    float pile[MAX_PILE_X];
    CozySnowball balls[MAX_SNOWBALLS];
    CozyBody snowman[MAX_SNOWMAN_PARTS];
    int snowman_count;
    CozyBody drag_ball;
    int interactive;
    int w, h;
    CozyMode mode;
    CozyPlace place;
    float intensity;
    float size;
    float speed;
    float wind;
    int garland;
    int frost;
    float time;
} CozyState;

void cozy_init(CozyState *s, int w, int h);
void cozy_resize(CozyState *s, int w, int h);
void cozy_set_mode(CozyState *s, CozyMode mode);
void cozy_plough(CozyState *s);
void cozy_update_spans(CozyState *s, const CozySpan *next_spans, int next_count);
void cozy_start_drag_ball(CozyState *s, float x, float y);
void cozy_move_drag_ball(CozyState *s, float x, float y);
void cozy_release_drag_ball(CozyState *s, float vx, float vy);
void cozy_add_snowman_ball(CozyState *s, float x, float y, float radius);
void cozy_clear_snowman(CozyState *s);
void cozy_step(CozyState *s, float dt);

#endif