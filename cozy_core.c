#include "cozy_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float frand(float a, float b) {
    return a + ((float)rand() / (float)RAND_MAX) * (b - a);
}

static void spawn_one(CozyParticle *p, const CozyState *s, int scatter) {
    float w = (float)(s->w > 0 ? s->w : 1920);
    float h = (float)(s->h > 0 ? s->h : 1080);
    float top_h = (s->place == PLACE_TOP_STRIP) ? 165.0f : h;

    p->x = frand(0.0f, w);
    p->y = scatter ? frand(0.0f, top_h) : frand(-30.0f, -4.0f);
    p->phase = frand(0.0f, 6.2831853f);
    p->alpha = 0.85f;

    switch (s->mode) {
        case MODE_RAIN:
            p->vx = -0.5f; p->vy = frand(10.0f, 15.0f); p->size = frand(9.0f, 15.0f); p->alpha = 0.45f;
            break;
        case MODE_LEAVES:
            p->vx = frand(0.5f, 1.5f); p->vy = frand(1.1f, 2.2f); p->size = frand(4.5f, 7.0f);
            break;
        case MODE_PETALS:
            p->vx = frand(0.3f, 1.1f); p->vy = frand(0.8f, 1.8f); p->size = frand(3.5f, 6.0f);
            break;
        case MODE_FIREFLIES:
            p->x = frand(20.0f, w - 20.0f); p->y = frand(h * 0.25f, h - 25.0f);
            p->vx = frand(-0.4f, 0.4f); p->vy = frand(-0.4f, 0.4f); p->size = frand(2.2f, 3.8f);
            break;
        case MODE_EMBERS:
            p->x = frand(40.0f, w > 80.0f ? w - 40.0f : 600.0f); p->y = h - 12.0f;
            p->vx = frand(-0.5f, 0.5f); p->vy = frand(-2.2f, -0.9f); p->size = frand(1.8f, 3.5f);
            break;
        case MODE_SNOW:
        default:
            p->vx = frand(-0.4f, 0.4f); p->vy = frand(0.9f, 2.4f); p->size = frand(1.8f, 4.0f);
            break;
    }
}

void cozy_init(CozyState *s, int w, int h) {
    memset(s, 0, sizeof(*s));
    s->w = w > 0 ? w : 1920;
    s->h = h > 0 ? h : 1080;
    s->mode = MODE_SNOW;
    s->place = PLACE_OVER;
    s->intensity = 0.7f;
    s->size = 1.0f;
    s->speed = 1.0f;
    s->wind = 0.2f;
    s->garland = 1;
    s->frost = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) spawn_one(&s->flakes[i], s, 1);
}

void cozy_resize(CozyState *s, int w, int h) {
    if (w > 0) s->w = w;
    if (h > 0) s->h = h;
}

void cozy_set_mode(CozyState *s, CozyMode mode) {
    s->mode = mode;
    for (int i = 0; i < MAX_PARTICLES; i++) spawn_one(&s->flakes[i], s, 1);
}

void cozy_plough(CozyState *s) {
    memset(s->pile, 0, sizeof(s->pile));
}

void cozy_step(CozyState *s, float dt) {
    s->time += dt;
    if (s->mode == MODE_CLEAR) return;

    int count = (int)(s->intensity * MAX_PARTICLES);
    if (count < 0) count = 0;
    if (count > MAX_PARTICLES) count = MAX_PARTICLES;

    int bins = s->w < MAX_PILE_X ? s->w : MAX_PILE_X;

    for (int i = 0; i < count; i++) {
        CozyParticle *p = &s->flakes[i];
        p->phase += 0.04f;

        if (s->mode == MODE_SNOW) {
            p->x += (p->vx + s->wind + sinf(p->phase) * 0.35f) * s->speed;
            p->y += p->vy * s->speed;

            if (s->place == PLACE_OVER) {
                for (int k = 0; k < s->span_count; k++) {
                    if (p->x >= s->spans[k].x1 && p->x <= s->spans[k].x2 &&
                        fabsf(p->y - (float)s->spans[k].y) < 3.0f) {
                        if ((rand() % 100) < 20) spawn_one(p, s, 0);
                        break;
                    }
                }
            }
            if (s->place != PLACE_TOP_STRIP && p->y >= (float)s->h - 2.0f) {
                int idx = (int)p->x;
                if (idx >= 0 && idx < bins && s->pile[idx] < 48.0f) s->pile[idx] += 0.35f;
                spawn_one(p, s, 0);
            }
        } else if (s->mode == MODE_RAIN) {
            p->x += (p->vx + s->wind * 0.5f) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y > (float)s->h) spawn_one(p, s, 0);
        } else if (s->mode == MODE_LEAVES || s->mode == MODE_PETALS) {
            float sway = (s->mode == MODE_PETALS) ? 1.1f : 0.8f;
            p->x += (p->vx + s->wind + sinf(p->phase * 0.85f) * sway) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y > (float)s->h) spawn_one(p, s, 0);
        } else if (s->mode == MODE_FIREFLIES) {
            p->x += (p->vx + cosf(p->phase * 0.6f) * 0.35f + s->wind * 0.2f) * s->speed;
            p->y += (p->vy + sinf(p->phase * 0.5f) * 0.35f) * s->speed;
            p->alpha = 0.25f + 0.65f * (0.5f + 0.5f * sinf(p->phase * 1.4f));
            if (p->y < 20.0f || p->y > (float)s->h - 20.0f) p->vy = -p->vy;
        } else if (s->mode == MODE_EMBERS) {
            p->x += (p->vx + s->wind * 0.3f + cosf(p->phase) * 0.4f) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y < (float)s->h * 0.42f) spawn_one(p, s, 0);
        }

        if (s->place == PLACE_TOP_STRIP && s->mode != MODE_FIREFLIES) {
            if (p->y > 165.0f) spawn_one(p, s, 0);
            else if (p->y > 110.0f) p->alpha = 0.85f * (1.0f - (p->y - 110.0f) / 55.0f);
        }

        if (p->x < 0.0f) p->x += (float)s->w;
        if (p->x > (float)s->w) p->x -= (float)s->w;
    }
}