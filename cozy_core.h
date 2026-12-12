#ifndef COZY_CORE_H
#define COZY_CORE_H

#define MAX_PARTICLES 280
#define MAX_WIN_SPANS 64
#define MAX_PILE_X    3840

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
    float x, y, vx, vy, size, phase, alpha;
} CozyParticle;

typedef struct {
    int x1, x2, y;
} CozySpan;

typedef struct {
    CozyParticle flakes[MAX_PARTICLES];
    CozySpan spans[MAX_WIN_SPANS];
    int span_count;
    float pile[MAX_PILE_X];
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
void cozy_step(CozyState *s, float dt);

#endif