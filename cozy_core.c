#include "cozy_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float frand(float a, float b) {
    return a + ((float)rand() / (float)RAND_MAX) * (b - a);
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void spawn_particle(CozyParticle *p, const CozyState *s, int scatter) {
    float w = (float)(s->w > 0 ? s->w : 1920);
    float h = (float)(s->h > 0 ? s->h : 1080);
    float top_h = (s->place == PLACE_TOP_STRIP) ? 165.0f : h;

    p->x = frand(0.0f, w);
    p->y = scatter ? frand(0.0f, top_h) : frand(-32.0f, -4.0f);
    p->phase = frand(0.0f, 6.2831853f);
    p->depth = frand(0.45f, 1.35f);
    p->alpha = clampf(0.45f + p->depth * 0.35f, 0.35f, 0.95f);
    p->falling_from_window = 0;

    switch (s->mode) {
        case MODE_RAIN:
            p->vx = -0.6f * p->depth;
            p->vy = frand(11.0f, 16.0f) * p->depth;
            p->size = frand(9.0f, 15.0f) * p->depth;
            p->alpha = clampf(0.32f + p->depth * 0.22f, 0.25f, 0.65f);
            break;
        case MODE_LEAVES:
            p->vx = frand(0.4f, 1.4f);
            p->vy = frand(1.0f, 2.0f) * p->depth;
            p->size = frand(4.2f, 6.8f) * p->depth;
            break;
        case MODE_PETALS:
            p->vx = frand(0.3f, 1.1f);
            p->vy = frand(0.8f, 1.7f) * p->depth;
            p->size = frand(3.2f, 5.5f) * p->depth;
            break;
        case MODE_FIREFLIES:
            p->x = frand(20.0f, w - 20.0f);
            p->y = frand(h * 0.25f, h - 25.0f);
            p->vx = frand(-0.35f, 0.35f);
            p->vy = frand(-0.35f, 0.35f);
            p->size = frand(2.0f, 3.6f);
            break;
        case MODE_EMBERS:
            p->x = frand(40.0f, w > 80.0f ? w - 40.0f : 600.0f);
            p->y = h - 12.0f;
            p->vx = frand(-0.45f, 0.45f);
            p->vy = frand(-2.4f, -1.0f) * p->depth;
            p->size = frand(1.6f, 3.2f) * p->depth;
            break;
        case MODE_SNOW:
        default:
            p->vx = frand(-0.35f, 0.35f);
            p->vy = frand(0.85f, 2.1f) * p->depth;
            p->size = frand(1.6f, 3.6f) * p->depth;
            break;
    }
}

static void smooth_pile(CozyState *s) {
    int bins = s->w < MAX_PILE_X ? s->w : MAX_PILE_X;
    if (bins < 3) return;
    for (int x = 1; x < bins - 1; x++) {
        float avg = (s->pile[x - 1] + s->pile[x] * 2.0f + s->pile[x + 1]) * 0.25f;
        s->pile[x] = s->pile[x] * 0.65f + avg * 0.35f;
    }
}

static void gather_snow_around(CozyState *s, float x, float y, float radius) {
    int bins = s->w < MAX_PILE_X ? s->w : MAX_PILE_X;
    int cx = (int)x;
    int r_bins = (int)radius + 8;

    for (int dx = -r_bins; dx <= r_bins; dx++) {
        int idx = cx + dx;
        if (idx >= 0 && idx < bins && s->pile[idx] > 0.2f) {
            float take = fminf(s->pile[idx], 0.45f);
            s->pile[idx] -= take;
        }
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        CozyParticle *p = &s->flakes[i];
        float dx = p->x - x;
        float dy = p->y - y;
        if (dx * dx + dy * dy <= (radius + 16.0f) * (radius + 16.0f)) {
            spawn_particle(p, s, 0);
        }
    }
}

static void drop_span_snow(CozyState *s, const CozySpan *old_span) {
    if (old_span->snow_h <= 0.5f) return;
    int drops = (int)clampf(old_span->snow_h * 0.65f, 1.0f, 24.0f);
    int placed = 0;

    for (int i = 0; i < MAX_PARTICLES && placed < drops; i++) {
        CozyParticle *p = &s->flakes[i];
        if (!p->falling_from_window && p->y > 0.0f && p->y < (float)s->h) continue;
        p->x = frand((float)old_span->x1, (float)old_span->x2);
        p->y = (float)old_span->y - frand(0.0f, old_span->snow_h);
        p->vx = frand(-0.5f, 0.5f) + s->wind * 0.35f;
        p->vy = frand(1.2f, 2.5f);
        p->size = frand(2.2f, 4.0f);
        p->alpha = 0.9f;
        p->falling_from_window = 1;
        placed++;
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
    s->interactive = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) {
        spawn_particle(&s->flakes[i], s, 1);
    }
}

void cozy_resize(CozyState *s, int w, int h) {
    if (w > 0) s->w = w;
    if (h > 0) s->h = h;
}

void cozy_set_mode(CozyState *s, CozyMode mode) {
    s->mode = mode;
    for (int i = 0; i < MAX_PARTICLES; i++) {
        spawn_particle(&s->flakes[i], s, 1);
    }
}

void cozy_plough(CozyState *s) {
    memset(s->pile, 0, sizeof(s->pile));
    for (int i = 0; i < s->span_count; i++) {
        s->spans[i].snow_h = 0.0f;
    }
}

void cozy_update_spans(CozyState *s, const CozySpan *next_spans, int next_count) {
    CozySpan prev[MAX_WIN_SPANS];
    int prev_count = s->span_count < MAX_WIN_SPANS ? s->span_count : MAX_WIN_SPANS;
    memcpy(prev, s->spans, sizeof(CozySpan) * (size_t)prev_count);

    for (int i = 0; i < prev_count; i++) {
        int matched = 0;
        for (int j = 0; j < next_count && j < MAX_WIN_SPANS; j++) {
            if (abs(prev[i].x1 - next_spans[j].x1) <= 6 &&
                abs(prev[i].x2 - next_spans[j].x2) <= 6 &&
                abs(prev[i].y  - next_spans[j].y)  <= 4) {
                matched = 1;
                break;
            }
        }
        if (!matched) {
            drop_span_snow(s, &prev[i]);
        }
    }

    s->span_count = 0;
    for (int j = 0; j < next_count && s->span_count < MAX_WIN_SPANS; j++) {
        float carried = 0.0f;
        for (int i = 0; i < prev_count; i++) {
            if (abs(prev[i].x1 - next_spans[j].x1) <= 6 &&
                abs(prev[i].x2 - next_spans[j].x2) <= 6 &&
                abs(prev[i].y  - next_spans[j].y)  <= 4) {
                carried = prev[i].snow_h;
                break;
            }
        }
        s->spans[s->span_count] = next_spans[j];
        s->spans[s->span_count].snow_h = carried;
        s->span_count++;
    }
}

void cozy_start_drag_ball(CozyState *s, float x, float y) {
    s->drag_ball.active = 1;
    s->drag_ball.x = x;
    s->drag_ball.y = y;
    s->drag_ball.vx = 0.0f;
    s->drag_ball.vy = 0.0f;
    s->drag_ball.radius = 10.0f;
    gather_snow_around(s, x, y, s->drag_ball.radius);
}

void cozy_move_drag_ball(CozyState *s, float x, float y) {
    if (!s->drag_ball.active) return;
    float dx = x - s->drag_ball.x;
    float dy = y - s->drag_ball.y;
    float dist = sqrtf(dx * dx + dy * dy);
    s->drag_ball.x = x;
    s->drag_ball.y = y;
    s->drag_ball.radius = clampf(s->drag_ball.radius + dist * 0.08f, 10.0f, 34.0f);
    gather_snow_around(s, x, y, s->drag_ball.radius);
}

void cozy_release_drag_ball(CozyState *s, float vx, float vy) {
    if (!s->drag_ball.active) return;
    for (int i = 0; i < MAX_SNOWBALLS; i++) {
        if (!s->balls[i].active) {
            s->balls[i].active = 1;
            s->balls[i].x = s->drag_ball.x;
            s->balls[i].y = s->drag_ball.y;
            s->balls[i].vx = clampf(vx, -14.0f, 14.0f);
            s->balls[i].vy = clampf(vy, -14.0f, 14.0f);
            s->balls[i].radius = s->drag_ball.radius;
            break;
        }
    }
    s->drag_ball.active = 0;
}

void cozy_add_snowman_ball(CozyState *s, float x, float y, float radius) {
    if (s->snowman_count >= MAX_SNOWMAN_PARTS) return;
    CozyBody *part = &s->snowman[s->snowman_count++];
    part->active = 1;
    part->is_snowman = 1;
    part->x = x;
    part->y = y;
    part->vx = 0.0f;
    part->vy = 0.0f;
    part->radius = clampf(radius, 12.0f, 38.0f);
}

void cozy_clear_snowman(CozyState *s) {
    memset(s->snowman, 0, sizeof(s->snowman));
    s->snowman_count = 0;
}

static void step_snowballs(CozyState *s, float dt) {
    float floor_y = (float)s->h;
    int bins = s->w < MAX_PILE_X ? s->w : MAX_PILE_X;

    for (int i = 0; i < MAX_SNOWBALLS; i++) {
        CozySnowball *b = &s->balls[i];
        if (!b->active) continue;

        b->vy += 22.0f * dt;
        b->x += b->vx;
        b->y += b->vy;

        if (b->x < b->radius) {
            b->x = b->radius;
            b->vx = -b->vx * 0.5f;
        } else if (b->x > (float)s->w - b->radius) {
            b->x = (float)s->w - b->radius;
            b->vx = -b->vx * 0.5f;
        }

        if (b->y + b->radius >= floor_y) {
            int cx = (int)b->x;
            for (int dx = -16; dx <= 16; dx++) {
                int idx = cx + dx;
                if (idx >= 0 && idx < bins && s->pile[idx] < 64.0f) {
                    s->pile[idx] += 2.0f;
                }
            }
            b->active = 0;
        }
    }

    for (int i = 0; i < s->snowman_count; i++) {
        CozyBody *m = &s->snowman[i];
        if (!m->active) continue;

        float support_y = floor_y;
        for (int j = 0; j < s->snowman_count; j++) {
            if (i == j || !s->snowman[j].active) continue;
            CozyBody *other = &s->snowman[j];
            float dx = fabsf(m->x - other->x);
            if (dx < m->radius + other->radius * 0.75f && other->y > m->y) {
                float top_of_other = other->y - other->radius;
                if (top_of_other < support_y) support_y = top_of_other;
            }
        }

        if (m->y + m->radius < support_y) {
            m->vy += 20.0f * dt;
            m->y += m->vy;
            if (m->y + m->radius >= support_y) {
                m->y = support_y - m->radius;
                m->vy = 0.0f;
            }
        }
    }
}

void cozy_step(CozyState *s, float dt) {
    static int smooth_div = 0;
    s->time += dt;
    step_snowballs(s, dt);
    if (s->mode == MODE_CLEAR) return;

    int count = (int)clampf((float)(s->intensity * MAX_PARTICLES), 0.0f, (float)MAX_PARTICLES);
    int bins = s->w < MAX_PILE_X ? s->w : MAX_PILE_X;

    for (int i = 0; i < count; i++) {
        CozyParticle *p = &s->flakes[i];
        p->phase += 0.035f * p->depth;

        if (s->mode == MODE_SNOW) {
            if (p->falling_from_window) {
                p->vy += 0.16f;
                p->x += (p->vx + s->wind * 0.35f) * s->speed;
                p->y += p->vy * s->speed;
            } else {
                float gust = sinf(p->phase) * 0.35f + cosf(p->phase * 0.45f) * 0.15f;
                p->x += (p->vx + s->wind * p->depth + gust) * s->speed;
                p->y += p->vy * s->speed;
            }

            if (s->place == PLACE_OVER) {
                for (int k = 0; k < s->span_count; k++) {
                    float surface = (float)s->spans[k].y - s->spans[k].snow_h;
                    if (p->x >= (float)s->spans[k].x1 && p->x <= (float)s->spans[k].x2 &&
                        p->y >= surface - 2.0f && p->y <= surface + 4.0f && p->vy > 0.0f) {
                        if (s->spans[k].snow_h < 24.0f) {
                            s->spans[k].snow_h += 0.22f;
                        } else {
                            int idx = (int)p->x;
                            if (idx >= 0 && idx < bins && s->pile[idx] < 64.0f) {
                                s->pile[idx] += 0.22f;
                            }
                        }
                        spawn_particle(p, s, 0);
                        break;
                    }
                }
            }

            if (s->place != PLACE_TOP_STRIP && p->y >= (float)s->h - 2.0f) {
                int idx = (int)p->x;
                if (idx >= 0 && idx < bins) {
                    for (int dx = -4; dx <= 4; dx++) {
                        int bidx = idx + dx;
                        if (bidx >= 0 && bidx < bins && s->pile[bidx] < 64.0f) {
                            float weight = 1.0f - (float)abs(dx) * 0.18f;
                            s->pile[bidx] += 0.32f * weight;
                        }
                    }
                }
                spawn_particle(p, s, 0);
            }
        } else if (s->mode == MODE_RAIN) {
            p->x += (p->vx + s->wind * 0.5f) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y > (float)s->h) spawn_particle(p, s, 0);
        } else if (s->mode == MODE_LEAVES || s->mode == MODE_PETALS) {
            float sway = (s->mode == MODE_PETALS) ? 1.1f : 0.85f;
            p->x += (p->vx + s->wind + sinf(p->phase * 0.85f) * sway) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y > (float)s->h) spawn_particle(p, s, 0);
        } else if (s->mode == MODE_FIREFLIES) {
            p->x += (p->vx + cosf(p->phase * 0.6f) * 0.35f + s->wind * 0.2f) * s->speed;
            p->y += (p->vy + sinf(p->phase * 0.5f) * 0.35f) * s->speed;
            p->alpha = 0.25f + 0.65f * (0.5f + 0.5f * sinf(p->phase * 1.4f));
            if (p->y < 20.0f || p->y > (float)s->h - 20.0f) p->vy = -p->vy;
        } else if (s->mode == MODE_EMBERS) {
            p->x += (p->vx + s->wind * 0.3f + cosf(p->phase) * 0.4f) * s->speed;
            p->y += p->vy * s->speed;
            if (p->y < (float)s->h * 0.42f) spawn_particle(p, s, 0);
        }

        if (s->place == PLACE_TOP_STRIP && s->mode != MODE_FIREFLIES) {
            if (p->y > 165.0f) spawn_particle(p, s, 0);
            else if (p->y > 110.0f) p->alpha = 0.85f * (1.0f - (p->y - 110.0f) / 55.0f);
        }

        if (p->x < 0.0f) p->x += (float)s->w;
        if (p->x > (float)s->w) p->x -= (float)s->w;
    }

    if (++smooth_div >= 6) {
        smooth_div = 0;
        smooth_pile(s);
    }
}