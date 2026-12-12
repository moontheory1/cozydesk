#define _POSIX_C_SOURCE 200809L
#include "cozy_core.h"
#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static CozyState g;
static volatile sig_atomic_t do_plough = 0;
static volatile sig_atomic_t do_frost = 0;

static void sig1(int s) { (void)s; do_plough = 1; }
static void sig2(int s) { (void)s; do_frost = 1; }

static void read_spans(void) {
    char path[256];
    snprintf(path, sizeof(path), "/run/user/%u/cozykde-windows.txt", (unsigned)getuid());
    FILE *f = fopen(path, "r");
    if (!f) { g.span_count = 0; return; }
    int n = 0, x1, x2, y;
    while (n < MAX_WIN_SPANS && fscanf(f, "%d %d %d", &x1, &x2, &y) == 3) {
        if (x2 > x1 + 10 && y > 0 && y < g.h - 20) {
            g.spans[n++] = (CozySpan){x1, x2, y};
        }
    }
    fclose(f);
    g.span_count = n;
}

static void draw_garland(cairo_t *cr) {
    if (!g.garland) return;
    cairo_set_source_rgba(cr, 0.2, 0.25, 0.22, 0.7);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, 0, 6);
    cairo_line_to(cr, g.w, 6);
    cairo_stroke(cr);

    const double cols[4][3] = {
        {1.0, 0.25, 0.25},
        {1.0, 0.82, 0.20},
        {0.25, 0.90, 0.45},
        {1.0, 0.95, 0.75}
    };
    for (int x = 24, idx = 0; x < g.w - 16; x += 48, idx++) {
        double glow = 0.45 + 0.55 * sin(g.time * 2.5 + idx);
        const double *c = cols[idx % 4];
        cairo_set_source_rgba(cr, c[0], c[1], c[2], glow);
        cairo_arc(cr, x, 12, 4.5, 0, 2 * G_PI);
        cairo_fill(cr);
    }
}

static void on_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
    (void)area; (void)data;
    cozy_resize(&g, w, h);

    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    draw_garland(cr);

    if (g.frost) {
        cairo_pattern_t *pat = cairo_pattern_create_linear(0, 0, 0, 120);
        cairo_pattern_add_color_stop_rgba(pat, 0.0, 0.85, 0.95, 1.0, 0.40);
        cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.85, 0.95, 1.0, 0.0);
        cairo_set_source(cr, pat);
        cairo_rectangle(cr, 0, 0, g.w, 120);
        cairo_fill(cr);
        cairo_pattern_destroy(pat);
    }

    if (g.mode == MODE_CLEAR) return;

    if (g.mode == MODE_SNOW && g.place != PLACE_TOP_STRIP) {
        int bins = g.w < MAX_PILE_X ? g.w : MAX_PILE_X;
        cairo_set_source_rgba(cr, 0.96, 0.98, 1.0, 0.88);
        cairo_move_to(cr, 0, g.h);
        for (int x = 0; x < bins; x++) cairo_line_to(cr, x, g.h - g.pile[x]);
        cairo_line_to(cr, bins, g.h);
        cairo_close_path(cr);
        cairo_fill(cr);
    }

    int count = (int)(g.intensity * MAX_PARTICLES);
    if (count > MAX_PARTICLES) count = MAX_PARTICLES;

    for (int i = 0; i < count; i++) {
        CozyParticle *p = &g.flakes[i];
        float r = p->size * g.size;
        if (g.mode == MODE_SNOW) {
            cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, p->alpha);
            cairo_arc(cr, p->x, p->y, r, 0, 2 * G_PI);
            cairo_fill(cr);
        } else if (g.mode == MODE_RAIN) {
            cairo_set_source_rgba(cr, 0.72, 0.86, 1.0, p->alpha);
            cairo_set_line_width(cr, 1.2);
            cairo_move_to(cr, p->x, p->y);
            cairo_line_to(cr, p->x + p->vx * 0.6, p->y + r);
            cairo_stroke(cr);
        } else if (g.mode == MODE_LEAVES) {
            cairo_set_source_rgba(cr, 0.86, 0.44, 0.16, p->alpha);
            cairo_arc(cr, p->x, p->y, r * 0.7, 0, 2 * G_PI);
            cairo_fill(cr);
        } else if (g.mode == MODE_PETALS) {
            cairo_set_source_rgba(cr, 1.0, 0.72, 0.84, p->alpha);
            cairo_arc(cr, p->x, p->y, r * 0.65, 0, 2 * G_PI);
            cairo_fill(cr);
        } else if (g.mode == MODE_FIREFLIES) {
            cairo_set_source_rgba(cr, 0.82, 1.0, 0.35, p->alpha * 0.25);
            cairo_arc(cr, p->x, p->y, r * 2.2, 0, 2 * G_PI);
            cairo_fill(cr);
            cairo_set_source_rgba(cr, 0.90, 1.0, 0.50, p->alpha);
            cairo_arc(cr, p->x, p->y, r * 0.7, 0, 2 * G_PI);
            cairo_fill(cr);
        } else if (g.mode == MODE_EMBERS) {
            cairo_set_source_rgba(cr, 1.0, 0.52, 0.12, p->alpha);
            cairo_arc(cr, p->x, p->y, r * 0.7, 0, 2 * G_PI);
            cairo_fill(cr);
        }
    }
}

static gboolean on_tick(gpointer area) {
    static int div = 0;
    if (do_plough) { do_plough = 0; cozy_plough(&g); }
    if (do_frost)  { do_frost = 0;  g.frost = !g.frost; }
    if (++div >= 15) { div = 0; read_spans(); }

    cozy_step(&g, 0.033f);
    gtk_widget_queue_draw(GTK_WIDGET(area));
    return G_SOURCE_CONTINUE;
}

static void click_through(GtkWidget *w) {
    GdkSurface *s = gtk_native_get_surface(GTK_NATIVE(w));
    if (s) {
        cairo_region_t *empty = cairo_region_create();
        gdk_surface_set_input_region(s, empty);
        cairo_region_destroy(empty);
    }
}

static void activate(GtkApplication *app, gpointer data) {
    (void)data;
    GtkWidget *win = gtk_application_window_new(app);
    gtk_layer_init_for_window(GTK_WINDOW(win));
    gtk_layer_set_layer(
        GTK_WINDOW(win),
        g.place == PLACE_DESKTOP ? GTK_LAYER_SHELL_LAYER_BACKGROUND : GTK_LAYER_SHELL_LAYER_OVERLAY
    );
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_TOP, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_exclusive_zone(GTK_WINDOW(win), -1);

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, "window { background-color: transparent; }");
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );

    GtkWidget *area = gtk_drawing_area_new();
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), on_draw, NULL, NULL);
    gtk_window_set_child(GTK_WINDOW(win), area);
    g_signal_connect(win, "realize", G_CALLBACK(click_through), NULL);

    gtk_window_present(GTK_WINDOW(win));
    g_timeout_add(33, on_tick, area);
}

int main(int argc, char **argv) {
    srand((unsigned int)time(NULL));
    cozy_init(&g, 1920, 1080);

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            i++;
            if (!strcmp(argv[i], "rain")) cozy_set_mode(&g, MODE_RAIN);
            else if (!strcmp(argv[i], "leaves")) cozy_set_mode(&g, MODE_LEAVES);
            else if (!strcmp(argv[i], "petals")) cozy_set_mode(&g, MODE_PETALS);
            else if (!strcmp(argv[i], "fireflies")) cozy_set_mode(&g, MODE_FIREFLIES);
            else if (!strcmp(argv[i], "embers")) cozy_set_mode(&g, MODE_EMBERS);
            else if (!strcmp(argv[i], "clear")) cozy_set_mode(&g, MODE_CLEAR);
            else cozy_set_mode(&g, MODE_SNOW);
        } else if (!strcmp(argv[i], "--place") && i + 1 < argc) {
            i++;
            if (!strcmp(argv[i], "desktop")) g.place = PLACE_DESKTOP;
            else if (!strcmp(argv[i], "top")) g.place = PLACE_TOP_STRIP;
            else g.place = PLACE_OVER;
        } else if (!strcmp(argv[i], "--intensity") && i + 1 < argc) g.intensity = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--size") && i + 1 < argc)      g.size = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc)     g.speed = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--wind") && i + 1 < argc)      g.wind = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--no-garland"))                g.garland = 0;
        else if (!strcmp(argv[i], "--frost"))                     g.frost = 1;
    }

    signal(SIGUSR1, sig1);
    signal(SIGUSR2, sig2);

    GtkApplication *app = gtk_application_new("io.github.cozydesk.linux", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int rc = g_application_run(G_APPLICATION(app), 0, NULL);
    g_object_unref(app);
    return rc;
}