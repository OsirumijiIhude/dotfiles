// Native parts of the bar (GTK 3), beside the song in island.c. Two kinds of module, chosen with "what" in config.jsonc:
//
//   spaces    three slots that never change width: the first workspace, the current one, the last one. Under the pointer the
//             outer two turn into arrows, and a click goes one workspace back or on, not to that number. After the last one,
//             "on" opens a new one. Scrolling does the same.
//   parts     adds to modules that are already on the bar, by their name in style.css:
//               "graphs": [names]             a faint graph of the last hour behind a reading. Its colour is what that
//                                             time was like: blue hardly used, green fine, amber busy, red worn out
//               "panels": {name: panel}       tells bar-panels when the pointer comes, goes or clicks there
//
// Build: ./build (waybar-start does it by itself).

#define _GNU_SOURCE
#include <dlfcn.h>
#include <gio/gio.h>
#include <gio/gunixsocketaddress.h>
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------- Waybar's interface for native modules, version 2 ----------

typedef struct wbcffi_module wbcffi_module;
typedef struct {
    wbcffi_module *obj;
    const char *waybar_version;
    GtkContainer *(*get_root_widget)(wbcffi_module *);
    void (*queue_update)(wbcffi_module *);
} wbcffi_init_info;
typedef struct { const char *key, *value; } wbcffi_config_entry;
const size_t wbcffi_version = 2;

typedef struct { int what; void *it; } Module;
enum { SPACES = 1, PARTS };

static JsonNode *setting(const wbcffi_config_entry *c, size_t n, const char *key) {
    for (size_t i = 0; i < n; i++) if (!strcmp(c[i].key, key)) return json_from_string(c[i].value, NULL);
    return NULL;
}
static GdkMonitor *monitor_of(GtkWidget *w) {
    // Waybar tells layer-shell which screen each bar is for. Asking GDK is only right once the bar is showing there.
    static GdkMonitor *(*told)(GtkWindow *);
    static gboolean looked;
    if (!looked) { looked = TRUE; *(void **)&told = dlsym(RTLD_DEFAULT, "gtk_layer_get_monitor"); }
    GtkWidget *top = gtk_widget_get_toplevel(w);
    GdkMonitor *m = told && GTK_IS_WINDOW(top) ? told(GTK_WINDOW(top)) : NULL;
    if (m) return m;
    GdkWindow *win = gtk_widget_get_window(top);
    return win ? gdk_display_get_monitor_at_window(gtk_widget_get_display(w), win) : NULL;
}

// ---------- One request, one answer, over a Unix socket; never waits ----------

typedef void (*Answer)(const char *text, gpointer data);
typedef struct { char *words; Answer then; gpointer data; GSocketConnection *link; GOutputStream *got; } Ask;
static void nobody_there(void);

static void ask_end(Ask *a) { g_clear_object(&a->link); g_clear_object(&a->got); g_free(a->words); g_free(a); }
static void ask_read(GObject *o, GAsyncResult *r, gpointer data) {
    Ask *a = data;
    if (g_output_stream_splice_finish(G_OUTPUT_STREAM(o), r, NULL) >= 0) {
        g_output_stream_write_all(a->got, "", 1, NULL, NULL, NULL);
        if (a->then) a->then(g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(a->got)), a->data);
    }
    ask_end(a);
}
static void ask_sent(GObject *o, GAsyncResult *r, gpointer data) {
    Ask *a = data;
    if (!g_output_stream_write_all_finish(G_OUTPUT_STREAM(o), r, NULL, NULL)) { ask_end(a); return; }
    // always wait for the answer: Hyprland can drop a request whose sender has already hung up
    a->got = g_memory_output_stream_new_resizable();
    g_output_stream_splice_async(a->got, g_io_stream_get_input_stream(G_IO_STREAM(a->link)), G_OUTPUT_STREAM_SPLICE_NONE, G_PRIORITY_DEFAULT, NULL, ask_read, a);
}
static void ask_linked(GObject *o, GAsyncResult *r, gpointer data) {
    Ask *a = data;
    a->link = g_socket_client_connect_finish(G_SOCKET_CLIENT(o), r, NULL);
    if (!a->link) { if (!a->then && !a->data) nobody_there(); ask_end(a); return; }
    g_output_stream_write_all_async(g_io_stream_get_output_stream(G_IO_STREAM(a->link)), a->words, strlen(a->words), G_PRIORITY_DEFAULT, NULL, ask_sent, a);
}
static void ask(const char *path, const char *words, Answer then, gpointer data) {
    Ask *a = g_new0(Ask, 1);
    a->words = g_strdup(words); a->then = then; a->data = data;
    GSocketClient *c = g_socket_client_new();
    GSocketAddress *to = g_unix_socket_address_new(path);
    g_socket_client_connect_async(c, G_SOCKET_CONNECTABLE(to), NULL, ask_linked, a);
    g_object_unref(to); g_object_unref(c);
}

// ---------- Workspaces ----------

enum { BACK, NOW, ON };
typedef struct { GtkWidget *row, *box[3], *label[3]; int over; } Spaces;
typedef struct { int x, y, active, number; } Screen;
typedef struct { int id, screen; } Space;
static struct {
    GList *views;
    GArray *used, *screens;            // the workspaces in use, in order; the screens and what each one shows
    GCancellable *stop;
    GDataInputStream *events;
    guint soon;
} hypr;

static char *hypr_path(const char *name) {
    return g_strdup_printf("%s/hypr/%s/%s", g_get_user_runtime_dir(), g_getenv("HYPRLAND_INSTANCE_SIGNATURE"), name);
}
static void hypr_ask(const char *words, Answer then) { char *p = hypr_path(".socket.sock"); ask(p, words, then, NULL); g_free(p); }

static Screen *mine(Spaces *s) {                          // the screen this bar is on
    GdkRectangle g = {0};
    GdkMonitor *m = monitor_of(s->row);
    if (m) gdk_monitor_get_geometry(m, &g);
    for (guint i = 0; hypr.screens && i < hypr.screens->len; i++) {
        Screen *c = &g_array_index(hypr.screens, Screen, i);
        if ((c->x == g.x && c->y == g.y) || hypr.screens->len == 1) return c;
    }
    return NULL;
}
static int step(Screen *c, int way) {                     // this screen's next workspace in use that way; past its last one, a new one
    int best = 0;
    for (guint i = 0; hypr.used && i < hypr.used->len; i++) {
        Space *w = &g_array_index(hypr.used, Space, i);
        if (w->screen != c->number) continue;
        if (way > 0 && w->id > c->active && !best) best = w->id;
        if (way < 0 && w->id < c->active) best = w->id;
    }
    if (best || way < 0) return best;
    best = c->active + 1;
    for (guint i = 0; i < hypr.used->len; i++) if (g_array_index(hypr.used, Space, i).id == best) best++;       // taken by another screen
    return best;
}
static void slot(Spaces *s, int i, const char *text, const char *class) {
    gtk_label_set_text(GTK_LABEL(s->label[i]), text);
    GtkStyleContext *c = gtk_widget_get_style_context(s->label[i]);
    for (const char **n = (const char *[]){"now", "side", "arrow", "none", NULL}; *n; n++)
        if (strcmp(*n, class)) gtk_style_context_remove_class(c, *n); else gtk_style_context_add_class(c, *n);
}
static void spaces_show(Spaces *s) {
    Screen *here = mine(s);
    if (!here || !here->active || !hypr.used->len) return;
    int now = here->active, first = now, last = now;
    for (guint i = 0; i < hypr.used->len; i++) {
        Space *w = &g_array_index(hypr.used, Space, i);
        if (w->screen == here->number) { first = MIN(first, w->id); last = MAX(last, w->id); }
    }
    char a[12] = "\u00b7", b[12], c[12] = "\u00b7";                     // a faint dot where there is nothing further
    if (first < now) g_snprintf(a, sizeof a, "%d", first);
    if (last > now) g_snprintf(c, sizeof c, "%d", last);
    g_snprintf(b, sizeof b, "%d", now);
    gboolean back = s->over == BACK && step(here, -1), on = s->over == ON;
    slot(s, BACK, back ? "\U000F0141" : a, back ? "arrow" : first < now ? "side" : "none");
    slot(s, NOW, b, "now");
    slot(s, ON, on ? (last > now ? "\U000F0142" : "\U000F0415") : c, on ? "arrow" : last > now ? "side" : "none");
}
static void spaces_show_all(void) { for (GList *l = hypr.views; l; l = l->next) spaces_show(l->data); }

static int by_number(gconstpointer a, gconstpointer b) { return ((const Space *)a)->id - ((const Space *)b)->id; }
static void got_workspaces(const char *text, gpointer unused) {
    (void)unused;
    JsonNode *n = json_from_string(text, NULL);
    if (n && JSON_NODE_HOLDS_ARRAY(n) && hypr.used) {
        JsonArray *a = json_node_get_array(n);
        g_array_set_size(hypr.used, 0);
        for (guint i = 0; i < json_array_get_length(a); i++) {
            JsonObject *o = json_array_get_object_element(a, i);
            Space w = {json_object_get_int_member_with_default(o, "id", 0), json_object_has_member(o, "monitorID") && !json_object_get_null_member(o, "monitorID") ? json_object_get_int_member_with_default(o, "monitorID", -1) : -1};
            if (w.id > 0) g_array_append_val(hypr.used, w);                   // special ones have negative numbers
        }
        g_array_sort(hypr.used, by_number);
        spaces_show_all();
    }
    g_clear_pointer(&n, json_node_unref);
}
static void got_monitors(const char *text, gpointer unused) {
    (void)unused;
    JsonNode *n = json_from_string(text, NULL);
    if (n && JSON_NODE_HOLDS_ARRAY(n) && hypr.screens) {
        JsonArray *a = json_node_get_array(n);
        g_array_set_size(hypr.screens, 0);
        for (guint i = 0; i < json_array_get_length(a); i++) {
            JsonObject *o = json_array_get_object_element(a, i);
            JsonObject *w = json_object_has_member(o, "activeWorkspace") ? json_object_get_object_member(o, "activeWorkspace") : NULL;
            Screen c = {json_object_get_int_member_with_default(o, "x", 0), json_object_get_int_member_with_default(o, "y", 0), w ? json_object_get_int_member_with_default(w, "id", 0) : 0, json_object_get_int_member_with_default(o, "id", 0)};
            g_array_append_val(hypr.screens, c);
        }
        spaces_show_all();
    }
    g_clear_pointer(&n, json_node_unref);
}
static gboolean look(gpointer unused) { (void)unused; hypr.soon = 0; hypr_ask("j/monitors", got_monitors); hypr_ask("j/workspaces", got_workspaces); return G_SOURCE_REMOVE; }

static void event_line(GObject *o, GAsyncResult *r, gpointer unused) {
    (void)unused;
    GError *e = NULL;
    char *line = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(o), r, NULL, &e);
    if (!line) { g_clear_error(&e); return; }                            // stopped, or Hyprland is gone
    if ((strstr(line, "workspace") || g_str_has_prefix(line, "focusedmon") || g_str_has_prefix(line, "monitor")) && !hypr.soon) hypr.soon = g_timeout_add(12, look, NULL);
    g_free(line);
    g_data_input_stream_read_line_async(G_DATA_INPUT_STREAM(o), G_PRIORITY_DEFAULT, hypr.stop, event_line, NULL);
}
static void events_linked(GObject *o, GAsyncResult *r, gpointer unused) {
    (void)unused;
    GSocketConnection *c = g_socket_client_connect_finish(G_SOCKET_CLIENT(o), r, NULL);
    if (!c) return;
    hypr.events = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(c)));
    g_object_set_data_full(G_OBJECT(hypr.events), "link", c, g_object_unref);
    g_data_input_stream_read_line_async(hypr.events, G_PRIORITY_DEFAULT, hypr.stop, event_line, NULL);
}
static void go(Spaces *s, int way) {
    Screen *here = mine(s);
    int to = here ? step(here, way) : 0;
    if (!to) return;
    char *w = g_strdup_printf("/dispatch hl.dsp.focus({ workspace = %d })", to);
    char *p = hypr_path(".socket.sock"); ask(p, w, NULL, s); g_free(p);
    g_free(w);
}
static gboolean space_pressed(GtkWidget *box, GdkEventButton *e, gpointer data) {
    Spaces *s = data;
    if (e->type != GDK_BUTTON_PRESS || e->button != 1) return FALSE;
    if (box == s->box[BACK]) go(s, -1); else if (box == s->box[ON]) go(s, 1);
    return TRUE;
}
static gboolean space_crossed(GtkWidget *box, GdkEventCrossing *e, gpointer data) {
    Spaces *s = data;
    s->over = NOW;
    if (e->type == GDK_ENTER_NOTIFY) s->over = box == s->box[BACK] ? BACK : box == s->box[ON] ? ON : NOW;
    spaces_show(s);
    return FALSE;
}
static gboolean space_scrolled(GtkWidget *box, GdkEventScroll *e, gpointer data) {
    (void)box;
    static double turned;                                  // touchpads and modern wheels send many small steps
    static guint32 then;
    if (e->direction == GDK_SCROLL_SMOOTH) {
        if (e->time - then > 400) turned = 0;
        then = e->time;
        turned += e->delta_y;
        if (fabs(turned) < 1) return TRUE;
        go(data, turned < 0 ? -1 : 1);
        turned = 0;
    } else if (!gdk_event_get_pointer_emulated((GdkEvent *)e)) {
        if (e->direction == GDK_SCROLL_UP) go(data, -1);
        if (e->direction == GDK_SCROLL_DOWN) go(data, 1);
    }
    return TRUE;
}
static void spaces_mapped(GtkWidget *w, gpointer data) { (void)w; (void)data; if (!hypr.soon) hypr.soon = g_timeout_add(300, look, NULL); }

static Spaces *spaces_new(GtkContainer *root) {
    Spaces *s = g_new0(Spaces, 1);
    s->over = NOW;
    s->row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_name(s->row, "spaces");
    for (int i = 0; i < 3; i++) {
        s->box[i] = gtk_event_box_new();
        s->label[i] = gtk_label_new("");
        gtk_container_add(GTK_CONTAINER(s->box[i]), s->label[i]);
        gtk_container_add(GTK_CONTAINER(s->row), s->box[i]);
        gtk_widget_add_events(s->box[i], GDK_BUTTON_PRESS_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
        g_signal_connect(s->box[i], "button-press-event", G_CALLBACK(space_pressed), s);
        g_signal_connect(s->box[i], "enter-notify-event", G_CALLBACK(space_crossed), s);
        g_signal_connect(s->box[i], "leave-notify-event", G_CALLBACK(space_crossed), s);
        g_signal_connect(s->box[i], "scroll-event", G_CALLBACK(space_scrolled), s);
    }
    g_signal_connect(s->row, "map", G_CALLBACK(spaces_mapped), s);
    gtk_container_add(root, s->row);
    gtk_widget_show_all(s->row);
    if (!hypr.views) {
        hypr.used = g_array_new(FALSE, FALSE, sizeof(Space));
        hypr.screens = g_array_new(FALSE, FALSE, sizeof(Screen));
        hypr.stop = g_cancellable_new();
        GSocketClient *c = g_socket_client_new();
        char *p = hypr_path(".socket2.sock");
        GSocketAddress *to = g_unix_socket_address_new(p);
        g_socket_client_connect_async(c, G_SOCKET_CONNECTABLE(to), hypr.stop, events_linked, NULL);
        g_object_unref(to); g_object_unref(c); g_free(p);
    }
    hypr.views = g_list_prepend(hypr.views, s);
    look(NULL);
    return s;
}
static void spaces_free(Spaces *s) {
    hypr.views = g_list_remove(hypr.views, s);
    for (int i = 0; i < 3; i++) g_signal_handlers_disconnect_by_data(s->box[i], s);
    g_signal_handlers_disconnect_by_data(s->row, s);
    gtk_widget_destroy(s->row);
    g_free(s);
    if (hypr.views) return;
    g_cancellable_cancel(hypr.stop);
    g_clear_object(&hypr.stop);
    g_clear_object(&hypr.events);
    if (hypr.soon) g_source_remove(hypr.soon);
    hypr.soon = 0;
    g_clear_pointer(&hypr.used, g_array_unref);
    g_clear_pointer(&hypr.screens, g_array_unref);
}

// ---------- Graphs behind the readings ----------

#define SAMPLES 60                     // minutes in a graph
#define EVERY 3                        // seconds between two readings; a point is the mean of a minute
#define KEEP 30                        // days that the readings are kept, in ~/.local/share/bar-stats, one file a day
typedef struct {
    double v[SAMPLES + 1];             // percentages; the last one is the minute that is going on. Below 0: the laptop was off
    double sum, heat;
    int count, hot;
    gint64 last;
} Series;                              // kept while the bar's program runs, also over a reload
static GHashTable *series;
static gint64 minute;                  // the one that is going on, since 1970
static const char *logged[] = {"custom-cpuinfo", "custom-gpuinfo", "memory"};          // columns of the log

static double total_memory(void) {                        // in GiB
    static double total;
    char *text = NULL;
    if (!total && g_file_get_contents("/proc/meminfo", &text, NULL, NULL)) total = g_ascii_strtod(text + strcspn(text, "0123456789"), NULL) / 1048576;
    g_free(text);
    return total;
}
static double reading(GtkWidget *label) {                 // "92% 76°" or "17.0G", as a percentage; -1 if there is none
    const char *t = gtk_label_get_text(GTK_LABEL(label));
    for (const char *p = t; *p; p++) if (g_ascii_isdigit(*p)) {
        char *end; double v = g_ascii_strtod(p, &end);
        if (*end == '%') return CLAMP(v, 0, 100);
        if (*end == 'G' && total_memory() > 0) return CLAMP(100 * v / total_memory(), 0, 100);
        p = end - 1;
        if (!*end) break;
    }
    return -1;
}
static void meaning(double load, gboolean memory, double rgb[3]) {
    static const double colour[4][3] = {{0.36, 0.62, 1.00}, {0.48, 0.85, 0.56}, {1.00, 0.72, 0.33}, {1.00, 0.36, 0.30}};
    const double *at = memory ? (const double[]){20, 50, 78, 92} : (const double[]){8, 40, 72, 93};
    int i = 0;
    while (i < 2 && load > at[i + 1]) i++;
    double f = CLAMP((load - at[i]) / (at[i + 1] - at[i]), 0, 1);
    for (int k = 0; k < 3; k++) rgb[k] = colour[i][k] + (colour[i + 1][k] - colour[i][k]) * f;
}
static Series *series_of(const char *name) {
    Series *s = series ? g_hash_table_lookup(series, name) : NULL;
    if (s) return s;
    if (!series) series = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    s = g_new0(Series, 1);
    for (int i = 0; i <= SAMPLES; i++) s->v[i] = -1;
    g_hash_table_insert(series, g_strdup(name), s);
    return s;
}
static char *log_path(gint64 at) {                        // the file of the day that this minute belongs to
    GDateTime *t = g_date_time_new_from_unix_local(at * 60);
    char *day = g_date_time_format(t, "%F.csv"), *path = g_build_filename(g_get_user_data_dir(), "bar-stats", day, NULL);
    g_free(day); g_date_time_unref(t);
    return path;
}
static void log_read(void) {                              // the last hour, from before the bar started
    minute = g_get_real_time() / 60000000;
    char *path[2] = {log_path(minute - SAMPLES), log_path(minute)};
    for (int f = !strcmp(path[0], path[1]); f < 2; f++) {
        char *text = NULL;
        if (!g_file_get_contents(path[f], &text, NULL, NULL)) continue;
        char **lines = g_strsplit(text, "\n", -1);
        for (char **l = lines; *l; l++) {
            char **c = g_strsplit(*l, ",", -1);
            gint64 ago = minute - g_ascii_strtoll(c[0] ? c[0] : "", NULL, 10);
            if (ago > 0 && ago <= SAMPLES)
                for (guint k = 0; k < G_N_ELEMENTS(logged) && c[k + 1]; k++)
                    if (*c[k + 1]) {
                        double v = CLAMP(g_ascii_strtod(c[k + 1], NULL), 0, 100);
                        series_of(logged[k])->v[SAMPLES - ago] = v;
                        if (ago == 1) series_of(logged[k])->v[SAMPLES] = v;           // until the first reading of this minute
                    }
            g_strfreev(c);
        }
        g_strfreev(lines); g_free(text);
    }
    g_free(path[0]); g_free(path[1]);
}
static void log_write(void) {                             // one line for the minute that has passed, and older files out
    GString *line = g_string_new(NULL);
    gboolean any = FALSE;
    g_string_printf(line, "%" G_GINT64_FORMAT, minute);
    for (guint k = 0; k < G_N_ELEMENTS(logged); k++) {
        Series *s = series_of(logged[k]);
        g_string_append_c(line, ',');
        if (s->count) { any = TRUE; g_string_append_printf(line, "%d", (int)round(s->sum / s->count)); }
    }
    for (guint k = 0; k < 2; k++) {
        Series *s = series_of(logged[k]);
        g_string_append_c(line, ',');
        if (s->hot) g_string_append_printf(line, "%d", (int)round(s->heat / s->hot));
    }
    g_string_append_c(line, '\n');
    char *path = log_path(minute), *dir = g_path_get_dirname(path);
    gboolean fresh = !g_file_test(path, G_FILE_TEST_EXISTS);
    g_mkdir_with_parents(dir, 0755);
    FILE *f = any ? fopen(path, "a") : NULL;
    if (f) {
        if (fresh) fputs("minute_since_1970,cpu_percent,gpu_percent,memory_percent,cpu_celsius,gpu_celsius\n", f);
        fputs(line->str, f);
        fclose(f);
    }
    GDir *d = fresh ? g_dir_open(dir, 0, NULL) : NULL;     // once a day
    char *old = log_path(minute - KEEP * 1440), *oldest = g_path_get_basename(old);
    for (const char *n; d && (n = g_dir_read_name(d));)
        if (strlen(n) == 14 && g_str_has_suffix(n, ".csv") && g_ascii_isdigit(*n) && strcmp(n, oldest) < 0) {
            char *gone = g_build_filename(dir, n, NULL); remove(gone); g_free(gone);
        }
    if (d) g_dir_close(d);
    g_free(old); g_free(oldest); g_free(path); g_free(dir); g_string_free(line, TRUE);
}
static void next_minute(void) {                           // when the clock has gone on: keep the minute, move the graphs
    gint64 now = g_get_real_time() / 60000000;
    if (now == minute) return;
    if (now > minute) log_write();
    int by = (int)CLAMP(now - minute, 0, SAMPLES);         // more than 1 after a sleep: that time stays empty
    for (guint k = 0; k < G_N_ELEMENTS(logged); k++) {
        Series *s = series_of(logged[k]);
        if (by) memmove(s->v, s->v + by, (SAMPLES + 1 - by) * sizeof(double));
        for (int i = SAMPLES + 1 - by; i <= SAMPLES; i++) s->v[i] = -1;
        s->sum = s->heat = s->count = s->hot = 0;
    }
    minute = now;
}
static double degrees(GtkWidget *label) {                 // "92% 76°": the number before the degree sign, 0 if there is none
    const char *t = gtk_label_get_text(GTK_LABEL(label)), *sign = strstr(t, "°"), *p = sign;
    while (p && p > t && g_ascii_isdigit(p[-1])) p--;
    return p ? g_ascii_strtod(p, NULL) : 0;
}

static gboolean graph_draw(GtkWidget *label, cairo_t *cr, gpointer data) {      // runs before the label draws its words
    (void)data;
    Series *s = series ? g_hash_table_lookup(series, gtk_widget_get_name(label)) : NULL;
    if (!s) return FALSE;
    gboolean memory = !strcmp(gtk_widget_get_name(label), "memory");
    double W = gtk_widget_get_allocated_width(label), H = gtk_widget_get_allocated_height(label) - 2, dx = W / SAMPLES, top = H * 0.16, room = H - top;
    GdkRGBA back = {0};
    gtk_style_context_lookup_color(gtk_widget_get_style_context(label), "main-bg", &back);
    gboolean light = 0.299 * back.red + 0.587 * back.green + 0.114 * back.blue > 0.55;      // a light bar needs darker, stronger graphs
    double shade = light ? 0.62 : 1;
    // Each part has the colour of the ten minutes around it
    cairo_pattern_t *colours = cairo_pattern_create_linear(0, 0, W, 0);
    for (int i = 0; i <= SAMPLES; i += 5) {
        double sum = 0, rgb[3]; int n = 0;
        for (int k = MAX(i - 5, 0); k <= MIN(i + 5, SAMPLES); k++) if (s->v[k] >= 0) { sum += s->v[k]; n++; }
        if (!n) continue;
        meaning(sum / n, memory, rgb);
        cairo_pattern_add_color_stop_rgb(colours, (double)i / SAMPLES, rgb[0] * shade, rgb[1] * shade, rgb[2] * shade);
    }
    #define Y(i) (H - (room - 1) * s->v[i] / 100)
    cairo_push_group(cr);
    for (int a = 0; a <= SAMPLES; a++) {                   // one shape for each stretch without a gap
        if (s->v[a] < 0) continue;
        int b = a;
        cairo_new_path(cr);
        cairo_move_to(cr, a * dx, Y(a));
        for (; b < SAMPLES && s->v[b + 1] >= 0; b++) cairo_curve_to(cr, (b + 0.5) * dx, Y(b), (b + 0.5) * dx, Y(b + 1), (b + 1) * dx, Y(b + 1));
        if (b > a) {
            cairo_path_t *line = cairo_copy_path(cr);
            cairo_line_to(cr, b * dx, H); cairo_line_to(cr, a * dx, H); cairo_close_path(cr);
            cairo_save(cr);
            cairo_clip(cr);
            cairo_pattern_t *down = cairo_pattern_create_linear(0, top, 0, H);
            cairo_pattern_add_color_stop_rgba(down, 0, 0, 0, 0, 0.22); cairo_pattern_add_color_stop_rgba(down, 1, 0, 0, 0, 0.04);
            cairo_set_source(cr, colours); cairo_mask(cr, down); cairo_pattern_destroy(down);
            cairo_restore(cr);
            cairo_push_group(cr);
            cairo_append_path(cr, line); cairo_path_destroy(line);
            cairo_set_line_width(cr, 1); cairo_set_source(cr, colours); cairo_stroke(cr);
            cairo_pop_group_to_source(cr); cairo_paint_with_alpha(cr, light ? 0.55 : 0.40);
        }
        a = b;
    }
    cairo_pattern_destroy(colours);
    cairo_pop_group_to_source(cr);
    cairo_pattern_t *ends = cairo_pattern_create_linear(0, 0, W, 0);                 // soft at both ends
    cairo_pattern_add_color_stop_rgba(ends, 0, 0, 0, 0, 0); cairo_pattern_add_color_stop_rgba(ends, 0.12, 0, 0, 0, 1);
    cairo_pattern_add_color_stop_rgba(ends, 0.94, 0, 0, 0, 1); cairo_pattern_add_color_stop_rgba(ends, 1, 0, 0, 0, 0);
    cairo_mask(cr, ends); cairo_pattern_destroy(ends);
    cairo_new_path(cr);
    return FALSE;
}

// ---------- Panels: a word to bar-panels when the pointer comes, goes or clicks ----------

typedef struct { GtkWidget *label, *box; char *panel; } Part;
typedef struct { GtkWidget *mark; JsonObject *click; JsonArray *graphs; GList *all; guint start, tick; int tries; } Parts;

static void nobody_there(void) {                           // bar-panels is not running: start it, at most every 10 seconds
    static gint64 last;
    gint64 now = g_get_monotonic_time();
    if (last && now - last < 10 * G_USEC_PER_SEC) return;
    last = now;
    char *path = g_build_filename(g_get_home_dir(), ".local/bin/bar-panels", NULL);
    if (g_file_test(path, G_FILE_TEST_IS_EXECUTABLE)) g_spawn_async(NULL, (char *[]){"setsid", "-f", path, NULL}, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL);
    g_free(path);
}
static void tell(Part *p, const char *what) {
    GdkRectangle g = {0};
    int x = 0, y = 0;
    GdkMonitor *m = monitor_of(p->box);
    if (m) gdk_monitor_get_geometry(m, &g);
    gtk_widget_translate_coordinates(p->box, gtk_widget_get_toplevel(p->box), 0, 0, &x, &y);
    char *words = g_strdup_printf("%s %s %d %d %d %d\n", what, p->panel, x, gtk_widget_get_allocated_width(p->box), g.x, g.y);
    char *path = g_build_filename(g_get_user_runtime_dir(), "bar-panels.sock", NULL);
    ask(path, words, NULL, NULL);
    g_free(path); g_free(words);
}
static gboolean part_crossed(GtkWidget *box, GdkEventCrossing *e, gpointer data) {
    (void)box;
    if (e->detail != GDK_NOTIFY_INFERIOR) tell(data, e->type == GDK_ENTER_NOTIFY ? "enter" : "leave");
    return FALSE;
}
static gboolean part_pressed(GtkWidget *box, GdkEvent *e, gpointer data) {      // "event" comes before Waybar's own click handler
    (void)box;
    if (e->type != GDK_BUTTON_PRESS || e->button.button != 1) return FALSE;
    tell(data, "click");
    return TRUE;
}
static gboolean sample(gpointer data) {
    Parts *ps = data;
    gint64 now = g_get_monotonic_time();
    if (series) next_minute();
    for (GList *l = ps->all; l; l = l->next) {
        Part *p = l->data;
        if (p->panel || !p->label) continue;
        Series *s = g_hash_table_lookup(series, gtk_widget_get_name(p->label));
        if (now - s->last > (EVERY * 1000 - 500) * 1000) {               // with several screens, one of the bars does it
            double v = reading(p->label), t = degrees(p->label);
            if (v < 0) continue;
            s->sum += v; s->count++; s->last = now;
            if (t > 0) { s->heat += t; s->hot++; }
            s->v[SAMPLES] = s->sum / s->count;
        }
        gtk_widget_queue_draw(p->label);
    }
    return G_SOURCE_CONTINUE;
}
static void part_add(Parts *ps, GtkWidget *label, const char *panel) {
    Part *p = g_new0(Part, 1);
    p->label = label; p->box = GTK_IS_LABEL(label) ? gtk_widget_get_ancestor(label, GTK_TYPE_EVENT_BOX) : label; p->panel = g_strdup(panel);
    g_object_add_weak_pointer(G_OBJECT(label), (gpointer *)&p->label);
    if (!p->box) p->box = label;
    g_object_add_weak_pointer(G_OBJECT(p->box), (gpointer *)&p->box);
    if (panel) {
        gtk_widget_add_events(p->box, GDK_BUTTON_PRESS_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        if (p->box != label) g_signal_connect(p->box, "event", G_CALLBACK(part_pressed), p);        // the song has its own clicks
        g_signal_connect(p->box, "leave-notify-event", G_CALLBACK(part_crossed), p);
        g_signal_connect(p->box, "enter-notify-event", G_CALLBACK(part_crossed), p);
    } else {
        if (!series) log_read();
        series_of(gtk_widget_get_name(label));
        g_signal_connect(label, "draw", G_CALLBACK(graph_draw), p);
        gtk_widget_queue_draw(label);                      // the last hour is there at once, not only when the number changes
    }
    ps->all = g_list_prepend(ps->all, p);
}
static void walk(GtkWidget *w, gpointer data) {
    Parts *ps = data;
    const char *name = gtk_widget_get_name(w);
    if ((GTK_IS_LABEL(w) || GTK_IS_DRAWING_AREA(w)) && gtk_widget_get_parent(w)) {
        for (guint i = 0; ps->graphs && i < json_array_get_length(ps->graphs); i++) if (!strcmp(name, json_array_get_string_element(ps->graphs, i))) part_add(ps, w, NULL);
        if (ps->click && json_object_has_member(ps->click, name)) part_add(ps, w, json_object_get_string_member(ps->click, name));
    }
    if (GTK_IS_CONTAINER(w)) gtk_container_forall(GTK_CONTAINER(w), walk, ps);
}
static void count_graphs(GtkWidget *w, gpointer data) {
    int *n = data;
    for (guint k = 0; GTK_IS_LABEL(w) && k < G_N_ELEMENTS(logged); k++) *n += !strcmp(gtk_widget_get_name(w), logged[k]);
    if (GTK_IS_CONTAINER(w)) gtk_container_forall(GTK_CONTAINER(w), count_graphs, n);
}
static gboolean parts_start(gpointer data) {               // once the whole bar has been built, and before it is seen
    Parts *ps = data;
    int there = 0;
    if (ps->graphs) count_graphs(gtk_widget_get_toplevel(ps->mark), &there);
    if (ps->graphs && there < (int)json_array_get_length(ps->graphs) && ps->tries++ < 40) {
        if (ps->tries == 1) { ps->start = g_timeout_add(50, parts_start, ps); return G_SOURCE_REMOVE; }
        return G_SOURCE_CONTINUE;
    }
    ps->start = 0;
    walk(gtk_widget_get_toplevel(ps->mark), ps);
    ps->tick = g_timeout_add_seconds(EVERY, sample, ps);
    return G_SOURCE_REMOVE;
}
static Parts *parts_new(GtkContainer *root, const wbcffi_config_entry *config, size_t count) {
    Parts *ps = g_new0(Parts, 1);
    JsonNode *g = setting(config, count, "graphs"), *c = setting(config, count, "panels");
    if (g && JSON_NODE_HOLDS_ARRAY(g)) ps->graphs = json_node_dup_array(g);
    if (c && JSON_NODE_HOLDS_OBJECT(c)) ps->click = json_node_dup_object(c);
    g_clear_pointer(&g, json_node_unref); g_clear_pointer(&c, json_node_unref);
    ps->mark = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(root, ps->mark);
    ps->start = g_idle_add_full(G_PRIORITY_HIGH, parts_start, ps, NULL);
    return ps;
}
static void parts_free(Parts *ps) {
    if (ps->start) g_source_remove(ps->start);
    if (ps->tick) g_source_remove(ps->tick);
    for (GList *l = ps->all; l; l = l->next) {
        Part *p = l->data;
        if (p->label) { g_signal_handlers_disconnect_by_data(p->label, p); g_object_remove_weak_pointer(G_OBJECT(p->label), (gpointer *)&p->label); }
        if (p->box) { g_signal_handlers_disconnect_by_data(p->box, p); g_object_remove_weak_pointer(G_OBJECT(p->box), (gpointer *)&p->box); }
        g_free(p->panel); g_free(p);
    }
    g_list_free(ps->all);
    g_clear_pointer(&ps->graphs, json_array_unref); g_clear_pointer(&ps->click, json_object_unref);
    g_free(ps);
}

// ---------- Coming and going ----------

void *wbcffi_init(const wbcffi_init_info *info, const wbcffi_config_entry *config, size_t count) {
    if (g_getenv("BAR_PLAIN")) return NULL;                   // see waybar-start: the bar kept dying
    JsonNode *n = setting(config, count, "what");
    const char *what = n && JSON_NODE_HOLDS_VALUE(n) ? json_node_get_string(n) : NULL;
    Module *m = g_new0(Module, 1);
    GtkContainer *root = info->get_root_widget(info->obj);
    if (!g_strcmp0(what, "spaces") && g_getenv("HYPRLAND_INSTANCE_SIGNATURE")) { m->what = SPACES; m->it = spaces_new(root); }
    else if (!g_strcmp0(what, "parts")) { m->what = PARTS; m->it = parts_new(root, config, count); }
    g_clear_pointer(&n, json_node_unref);
    if (!m->it) { g_free(m); return NULL; }
    return m;
}
void wbcffi_deinit(void *instance) {
    Module *m = instance;
    if (m->what == SPACES) spaces_free(m->it); else parts_free(m->it);
    g_free(m);
}
