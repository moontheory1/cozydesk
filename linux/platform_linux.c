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
static GtkWidget *g_win = NULL;
static GtkWidget *g_dash = NULL;
static volatile sig_atomic_t do_plough = 0;
static volatile sig_atomic_t do_frost = 0;
static volatile sig_atomic_t do_interact = 0;
static volatile sig_atomic_t do_dash = 0;
static double last_x = 0.0, last_y = 0.0;
static int dragging = 0;

static void sig1(int s) { (void)s; do_plough = 1; }
static void sig2(int s) { (void)s; do_frost = 1; }
static void sig_interact(int s) { (void)s; do_interact = 1; }
static void sig_dash(int s) { (void)s; do_dash = 1; }

static void update_input_region(void) {
    if (!g_win) return;
    GdkSurface *surf = gtk_native_get_surface(GTK_NATIVE(g_win));
    if (!surf) return;

    cairo_region_t *reg = cairo_region_create();
    if (g.interactive) {
        cairo_rectangle_int_t full = {0, 0, g.w, g.h};
        cairo_region_union_rectangle(reg, &full);
    }
    gdk_surface_set_input_region(surf, reg);
    cairo_region_destroy(reg);
}

static void keep_over_desktop(void) {
    if (!g_win) return;
    gtk_layer_set_layer(
        GTK_WINDOW(g_win),
        g.place == PLACE_DESKTOP ? GTK_LAYER_SHELL_LAYER_BACKGROUND : GTK_LAYER_SHELL_LAYER_OVERLAY
    );
    gtk_widget_set_visible(g_win, TRUE);
    gtk_window_present(GTK_WINDOW(g_win));
    update_input_region();
}

static void read_spans(void) {
    char path[256];
    snprintf(path, sizeof(path), "/run/user/%u/cozykde-windows.txt", (unsigned)getuid());
    FILE *f = fopen(path, "r");
    if (!f) {
        cozy_update_spans(&g, NULL, 0);
        return;
    }
    CozySpan next[MAX_WIN_SPANS];
    int n = 0, x1, x2, y;
    while (n < MAX_WIN_SPANS && fscanf(f, "%d %d %d", &x1, &x2, &y) == 3) {
        if (x2 > x1 + 10 && y > 0 && y < g.h - 20) {
            next[n++] = (CozySpan){x1, x2, y, 0.0f};
        }
    }
    fclose(f);
    cozy_update_spans(&g, next, n);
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

static void draw_snow_bodies(cairo_t *cr) {
    cairo_set_source_rgba(cr, 0.97, 0.99, 1.0, 0.95);
    for (int i = 0; i < g.snowman_count; i++) {
        if (g.snowman[i].active) {
            cairo_arc(cr, g.snowman[i].x, g.snowman[i].y, g.snowman[i].radius, 0, 2 * G_PI);
            cairo_fill(cr);
        }
    }
    for (int i = 0; i < MAX_SNOWBALLS; i++) {
        if (g.balls[i].active) {
            cairo_arc(cr, g.balls[i].x, g.balls[i].y, g.balls[i].radius, 0, 2 * G_PI);
            cairo_fill(cr);
        }
    }
    if (g.drag_ball.active) {
        cairo_arc(cr, g.drag_ball.x, g.drag_ball.y, g.drag_ball.radius, 0, 2 * G_PI);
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

    if (g.mode != MODE_CLEAR) {
        if (g.mode == MODE_SNOW && g.place != PLACE_TOP_STRIP) {
            int bins = g.w < MAX_PILE_X ? g.w : MAX_PILE_X;
            cairo_set_source_rgba(cr, 0.96, 0.98, 1.0, 0.90);
            cairo_move_to(cr, 0, g.h);
            for (int x = 0; x < bins; x++) cairo_line_to(cr, x, g.h - g.pile[x]);
            cairo_line_to(cr, bins, g.h);
            cairo_close_path(cr);
            cairo_fill(cr);

            for (int k = 0; k < g.span_count; k++) {
                if (g.spans[k].snow_h > 0.2f) {
                    cairo_move_to(cr, g.spans[k].x1, g.spans[k].y);
                    cairo_line_to(cr, g.spans[k].x1, g.spans[k].y - g.spans[k].snow_h);
                    cairo_line_to(cr, g.spans[k].x2, g.spans[k].y - g.spans[k].snow_h);
                    cairo_line_to(cr, g.spans[k].x2, g.spans[k].y);
                    cairo_close_path(cr);
                    cairo_fill(cr);
                }
            }
        }

        int count = (int)(g.intensity * MAX_PARTICLES);
        if (count > MAX_PARTICLES) count = MAX_PARTICLES;

        for (int i = 0; i < count; i++) {
            CozyParticle *p = &g.flakes[i];
            float r = p->size * g.size;
            if (g.mode == MODE_SNOW) {
                cairo_pattern_t *grad = cairo_pattern_create_radial(p->x, p->y, 0.0, p->x, p->y, r * 1.35);
                cairo_pattern_add_color_stop_rgba(grad, 0.0, 1.0, 1.0, 1.0, p->alpha);
                cairo_pattern_add_color_stop_rgba(grad, 0.7, 0.95, 0.98, 1.0, p->alpha * 0.55);
                cairo_pattern_add_color_stop_rgba(grad, 1.0, 0.90, 0.96, 1.0, 0.0);
                cairo_set_source(cr, grad);
                cairo_arc(cr, p->x, p->y, r * 1.35, 0, 2 * G_PI);
                cairo_fill(cr);
                cairo_pattern_destroy(grad);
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

    draw_snow_bodies(cr);
}

static void on_dash_destroy(GtkWidget *w, gpointer data) {
    (void)w;
    GtkWidget **ptr = (GtkWidget **)data;
    if (ptr) *ptr = NULL;
}

static void on_mode_changed(GtkComboBoxText *combo, gpointer data) {
    (void)data;
    int idx = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
    if (idx >= MODE_SNOW && idx <= MODE_CLEAR) cozy_set_mode(&g, (CozyMode)idx);
}

static void on_place_changed(GtkComboBoxText *combo, gpointer data) {
    (void)data;
    int idx = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
    if (idx >= PLACE_OVER && idx <= PLACE_TOP_STRIP) {
        g.place = (CozyPlace)idx;
        keep_over_desktop();
    }
}

static void on_intensity_changed(GtkRange *range, gpointer data) { (void)data; g.intensity = (float)gtk_range_get_value(range); }
static void on_size_changed(GtkRange *range, gpointer data)      { (void)data; g.size = (float)gtk_range_get_value(range); }
static void on_speed_changed(GtkRange *range, gpointer data)     { (void)data; g.speed = (float)gtk_range_get_value(range); }
static void on_wind_changed(GtkRange *range, gpointer data)      { (void)data; g.wind = (float)gtk_range_get_value(range); }

static void on_garland_toggled(GtkCheckButton *btn, gpointer data)  { (void)data; g.garland = gtk_check_button_get_active(btn) ? 1 : 0; }
static void on_frost_toggled(GtkCheckButton *btn, gpointer data)    { (void)data; g.frost = gtk_check_button_get_active(btn) ? 1 : 0; }
static void on_interact_toggled(GtkCheckButton *btn, gpointer data) {
    (void)data;
    g.interactive = gtk_check_button_get_active(btn) ? 1 : 0;
    update_input_region();
}

static void on_plough_clicked(GtkButton *btn, gpointer data)     { (void)btn; (void)data; cozy_plough(&g); }
static void on_throw_ball_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    cozy_start_drag_ball(&g, (float)g.w * 0.5f, (float)g.h * 0.25f);
    cozy_release_drag_ball(&g, 5.0f, -3.5f);
}
static void on_add_snowman_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    float rad = 28.0f - (float)(g.snowman_count % 3) * 5.0f;
    cozy_add_snowman_ball(&g, (float)g.w * 0.75f, (float)g.h - 140.0f, rad);
}
static void on_clear_snowman_clicked(GtkButton *btn, gpointer data) { (void)btn; (void)data; cozy_clear_snowman(&g); }

static void add_slider_row(GtkWidget *box, const char *label, double min_v, double max_v, double step, double cur, GCallback cb) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, min_v, max_v, step);
    gtk_range_set_value(GTK_RANGE(scale), cur);
    g_signal_connect(scale, "value-changed", cb, NULL);
    gtk_box_append(GTK_BOX(row), lbl);
    gtk_box_append(GTK_BOX(row), scale);
    gtk_box_append(GTK_BOX(box), row);
}

static void open_dashboard(GtkApplication *app) {
    if (g_dash) {
        gtk_window_present(GTK_WINDOW(g_dash));
        return;
    }
    GtkWidget *dash = gtk_application_window_new(app);
    g_dash = dash;
    gtk_window_set_title(GTK_WINDOW(dash), "CozyDesk Dashboard");
    gtk_window_set_default_size(GTK_WINDOW(dash), 340, 560);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 14);
    gtk_widget_set_margin_bottom(box, 14);
    gtk_widget_set_margin_start(box, 14);
    gtk_widget_set_margin_end(box, 14);
    gtk_window_set_child(GTK_WINDOW(dash), box);

    GtkWidget *mode_lbl = gtk_label_new("Weather / Seasonal Mode");
    gtk_widget_set_halign(mode_lbl, GTK_ALIGN_START);
    GtkWidget *mode_combo = gtk_combo_box_text_new();
    const char *modes[] = {"Snow", "Rain", "Leaves", "Petals", "Fireflies", "Embers", "Clear"};
    for (int i = 0; i < 7; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode_combo), modes[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(mode_combo), (int)g.mode);
    g_signal_connect(mode_combo, "changed", G_CALLBACK(on_mode_changed), NULL);
    gtk_box_append(GTK_BOX(box), mode_lbl);
    gtk_box_append(GTK_BOX(box), mode_combo);

    GtkWidget *place_lbl = gtk_label_new("Layer Placement");
    gtk_widget_set_halign(place_lbl, GTK_ALIGN_START);
    GtkWidget *place_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(place_combo), "Over Windows");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(place_combo), "Wallpaper Only");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(place_combo), "Top Strip");
    gtk_combo_box_set_active(GTK_COMBO_BOX(place_combo), (int)g.place);
    g_signal_connect(place_combo, "changed", G_CALLBACK(on_place_changed), NULL);
    gtk_box_append(GTK_BOX(box), place_lbl);
    gtk_box_append(GTK_BOX(box), place_combo);

    add_slider_row(box, "Intensity", 0.0, 1.0, 0.05, g.intensity, G_CALLBACK(on_intensity_changed));
    add_slider_row(box, "Particle Size", 0.5, 2.0, 0.05, g.size, G_CALLBACK(on_size_changed));
    add_slider_row(box, "Fall Speed", 0.2, 2.5, 0.05, g.speed, G_CALLBACK(on_speed_changed));
    add_slider_row(box, "Wind", -2.5, 2.5, 0.05, g.wind, G_CALLBACK(on_wind_changed));

    GtkWidget *chk_garland = gtk_check_button_new_with_label("Top Garland");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_garland), g.garland != 0);
    g_signal_connect(chk_garland, "toggled", G_CALLBACK(on_garland_toggled), NULL);
    gtk_box_append(GTK_BOX(box), chk_garland);

    GtkWidget *chk_frost = gtk_check_button_new_with_label("Frost Edge");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_frost), g.frost != 0);
    g_signal_connect(chk_frost, "toggled", G_CALLBACK(on_frost_toggled), NULL);
    gtk_box_append(GTK_BOX(box), chk_frost);

    GtkWidget *chk_interact = gtk_check_button_new_with_label("Interactive Snowball / Snowman Mouse");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_interact), g.interactive != 0);
    g_signal_connect(chk_interact, "toggled", G_CALLBACK(on_interact_toggled), NULL);
    gtk_box_append(GTK_BOX(box), chk_interact);

    GtkWidget *btn_plough = gtk_button_new_with_label("Snowplough (Clear Piles)");
    g_signal_connect(btn_plough, "clicked", G_CALLBACK(on_plough_clicked), NULL);
    gtk_box_append(GTK_BOX(box), btn_plough);

    GtkWidget *btn_ball = gtk_button_new_with_label("Throw Snowball");
    g_signal_connect(btn_ball, "clicked", G_CALLBACK(on_throw_ball_clicked), NULL);
    gtk_box_append(GTK_BOX(box), btn_ball);

    GtkWidget *btn_man = gtk_button_new_with_label("Add Snowman Ball");
    g_signal_connect(btn_man, "clicked", G_CALLBACK(on_add_snowman_clicked), NULL);
    gtk_box_append(GTK_BOX(box), btn_man);

    GtkWidget *btn_clr_man = gtk_button_new_with_label("Clear Snowman");
    g_signal_connect(btn_clr_man, "clicked", G_CALLBACK(on_clear_snowman_clicked), NULL);
    gtk_box_append(GTK_BOX(box), btn_clr_man);

    g_signal_connect(dash, "destroy", G_CALLBACK(on_dash_destroy), &g_dash);
    gtk_window_present(GTK_WINDOW(dash));
}

static void on_press(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
    (void)gesture; (void)n_press; (void)data;
    if (!g.interactive) return;
    dragging = 1;
    last_x = x;
    last_y = y;
    cozy_start_drag_ball(&g, (float)x, (float)y);
}

static void on_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
    (void)ctrl; (void)data;
    if (!g.interactive || !dragging) return;
    last_x = x;
    last_y = y;
    cozy_move_drag_ball(&g, (float)x, (float)y);
}

static void on_release(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
    (void)gesture; (void)n_press; (void)data;
    if (!g.interactive || !dragging) return;
    dragging = 0;
    float vx = (float)(x - last_x) * 0.25f;
    float vy = (float)(y - last_y) * 0.25f - 2.0f;
    cozy_release_drag_ball(&g, vx, vy);
}

static void on_right_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
    (void)gesture; (void)n_press; (void)data;
    if (!g.interactive) return;
    float rad = 28.0f - (float)(g.snowman_count % 3) * 5.0f;
    cozy_add_snowman_ball(&g, (float)x, (float)y, rad);
}

static gboolean on_tick(gpointer area) {
    static int div = 0;
    if (do_plough)   { do_plough = 0;   cozy_plough(&g); }
    if (do_frost)    { do_frost = 0;    g.frost = !g.frost; }
    if (do_interact) { do_interact = 0; g.interactive = !g.interactive; }
    if (do_dash)     { do_dash = 0;     if (g_win) open_dashboard(gtk_window_get_application(GTK_WINDOW(g_win))); }
    if (++div >= 15) { div = 0; read_spans(); }

    keep_over_desktop();
    cozy_step(&g, 0.033f);
    gtk_widget_queue_draw(GTK_WIDGET(area));
    return G_SOURCE_CONTINUE;
}

static void on_realize(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    keep_over_desktop();
}

static void activate(GtkApplication *app, gpointer data) {
    (void)data;
    GtkWidget *win = gtk_application_window_new(app);
    g_win = win;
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

    GtkGesture *left = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(left), GDK_BUTTON_PRIMARY);
    g_signal_connect(left, "pressed", G_CALLBACK(on_press), NULL);
    g_signal_connect(left, "released", G_CALLBACK(on_release), NULL);
    gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(left));

    GtkGesture *right = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(right), GDK_BUTTON_SECONDARY);
    g_signal_connect(right, "pressed", G_CALLBACK(on_right_click), NULL);
    gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(right));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_motion), NULL);
    gtk_widget_add_controller(area, motion);

    g_signal_connect(win, "realize", G_CALLBACK(on_realize), NULL);

    gtk_window_present(GTK_WINDOW(win));
    open_dashboard(app);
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
        else if (!strcmp(argv[i], "--interactive"))               g.interactive = 1;
    }

    signal(SIGUSR1, sig1);
    signal(SIGUSR2, sig2);
    signal(SIGTERM, sig_interact);
    signal(SIGHUP, sig_dash);

    GtkApplication *app = gtk_application_new("io.github.cozydesk.linux", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int rc = g_application_run(G_APPLICATION(app), 0, NULL);
    g_object_unref(app);
    return rc;
}