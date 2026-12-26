// The media island: a native Waybar widget (GTK 3).
//
// A round cover with the song's progress as a ring around it, and one line of text: the title, which glides into the line
// of the lyrics being sung and comes back in the instrumental parts. Lines too long for the island pan across it in the time
// they are sung. The controls appear only under the pointer. When nothing plays the island gets short but stays, with the last song
// and a play sign: a click goes on with it.
//
// Its length balances the bar: with the things to its right it is as long as everything on the left side. A song with a longer
// title or longer lyrics gets a little more, once for the whole song, so nothing moves from line to line. When nothing
// has played for a while it leaves its room to the name of the window in the middle. It is drawn only when something changes:
// once every second or so for the ring, and on every frame only for the third of a second that something glides.
//
//   click the cover    play / pause              click the text    go to the player's window
//   scroll             5 seconds back / forward  hover             play / pause on the cover, previous and next on the right,
//                                                                  and bar-panels opens the song's details below
//
// `waybar-island feed` tells it what is playing. All bars share one feed. Build: ./build (waybar-start does it by itself).

#include <gio/gio.h>
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>
#include <math.h>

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

// ---------- Measures ----------

#define WIDTH 372              // of the island until the bar has been measured (see balance)
#define SHORT 200              // its length when nothing has played for a while
#define LONGER 90              // it may get this much longer than balance asks, for a long title or long lyrics
#define TITLE_BUSY 26          // letters of the window's name while a song is on the bar
#define TITLE_FREE 84          // and while there is none
#define PILL 32                // its height, like the other pills
#define COVER 22               // width and height of the cover
#define COVER_FILE 256         // width and height of the picture the feed writes
#define RING 13.2              // from the middle of the cover to the progress line around it
#define TEXT_LEFT 40           // where the text begins
#define TEXT_RIGHT 12          // room left after it
#define HEART 15               // room for the heart of a song that is in Liked Songs
#define CONTROLS 56            // room the controls take while hovering
#define FADE 16                // width over which text fades out at the edges
#define GLIDE 0.34             // seconds for one text to replace another
#define TITLE_FIRST 4.0        // seconds a new song shows its title before the lyrics start

enum { NOWHERE, ON_COVER, ON_PREVIOUS, ON_NEXT, ON_TEXT };

typedef struct { double at; char *text; } Line;

// ---------- The song, shared by the bars of all screens ----------

static struct {
    int users;
    GList *views;
    GSubprocess *feed;
    GOutputStream *say;
    GCancellable *stop;
    guint retry;
    gboolean on, playing, idle, liked, has_accent;       // idle: not played for a while
    char *title, *artist, *album, *cover_path;
    double length, start, position, since;       // since: when this song came up
    GdkRGBA accent;
    GdkPixbuf *cover;
    Line *lines;
    int count, version;                          // version: goes up when the title or the lyrics change
} song;

typedef struct {
    char *markup;                                // what it says; compared to notice a change
    gboolean lyric;
    PangoLayout *layout;
    int width, height;
    double from, until;                          // when it came, and when the next line comes
} Text;

typedef struct {
    GtkWidget *area;
    guint tick, timer;
    double frame;                                // time of the last drawn frame
    double shown, hover, alive;                  // 0 to 1: the island is there / the controls are out / it plays
    gboolean inside;
    int over;
    Text now, before;
    double scroll;
    double width;                                // as it is drawn; glides to target
    int target, asked, need, measured;           // asked: the room it has on the bar; need: for all its text, of song version "measured"
    GtkWidget *left, *right, *middle, *name;     // of the bar: its two sides, the pill between them, the window's name in that pill
} View;

static double clock_now(void) { return g_get_monotonic_time() / 1e6; }
static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
static double ease_out(double t) { t = 1 - clampd(t, 0, 1); return 1 - t * t * t; }
static double smooth(double t) { t = clampd(t, 0, 1); return t * t * (3 - 2 * t); }
static double song_position(void) {
    double p = song.playing ? clock_now() - song.start : song.position;
    return song.length > 0 ? clampd(p, 0, song.length) : MAX(p, 0);
}

static void view_refresh(View *v);
static void feed_begin(void);

static void tell(const char *words) {
    if (!song.say) return;
    char *line = g_strconcat(words, "\n", NULL);
    g_output_stream_write_all(song.say, line, strlen(line), NULL, NULL, NULL);
    g_output_stream_flush(song.say, NULL, NULL);
    g_free(line);
}

static void lines_clear(void) {
    for (int i = 0; i < song.count; i++) g_free(song.lines[i].text);
    g_clear_pointer(&song.lines, g_free);
    song.count = 0;
}

static gboolean set_string(char **where, const char *value) {
    if (g_strcmp0(*where, value) == 0) return FALSE;
    g_free(*where);
    *where = g_strdup(value);
    return TRUE;
}

static const char *text_of(JsonObject *o, const char *key) {
    JsonNode *n = json_object_get_member(o, key);
    return n && JSON_NODE_HOLDS_VALUE(n) && json_node_get_value_type(n) == G_TYPE_STRING ? json_node_get_string(n) : NULL;
}
static double number_of(JsonObject *o, const char *key) {
    JsonNode *n = json_object_get_member(o, key);
    return n && JSON_NODE_HOLDS_VALUE(n) && json_node_get_value_type(n) != G_TYPE_STRING ? json_node_get_double(n) : 0;
}

static void pixels_free(guchar *pixels, gpointer unused) { (void)unused; g_free(pixels); }

static GdkPixbuf *cover_read(const char *path) {           // plain RGB pixels, written by the feed
    char *pixels = NULL;
    gsize length = 0;
    if (!g_file_get_contents(path, &pixels, &length, NULL)) return NULL;
    if (length == COVER_FILE * COVER_FILE * 3)
        return gdk_pixbuf_new_from_data((guchar *)pixels, GDK_COLORSPACE_RGB, FALSE, 8, COVER_FILE, COVER_FILE, COVER_FILE * 3, pixels_free, NULL);
    g_free(pixels);
    return NULL;
}

static void song_from(JsonObject *o) {
    gboolean was_on = song.on;
    song.on = json_object_get_boolean_member_with_default(o, "on", FALSE);
    if (!song.on) return;                         // keep the rest: it is still drawn while the island leaves
    song.playing = json_object_get_boolean_member_with_default(o, "playing", FALSE);
    song.idle = json_object_get_boolean_member_with_default(o, "idle", FALSE);
    gboolean other = set_string(&song.title, text_of(o, "title"));
    other |= set_string(&song.artist, text_of(o, "artist"));
    if (other || !was_on) song.since = clock_now();
    int lines_before = song.count;
    if (other) song.version++;
    set_string(&song.album, text_of(o, "album"));
    JsonNode *liked = json_object_get_member(o, "liked");
    song.liked = liked && JSON_NODE_HOLDS_VALUE(liked) && json_node_get_boolean(liked);
    song.length = number_of(o, "length");
    song.start = number_of(o, "start");
    song.position = number_of(o, "position");
    const char *accent = text_of(o, "accent");
    if (accent) song.has_accent = gdk_rgba_parse(&song.accent, accent);
    else if (other) song.has_accent = FALSE;
    const char *cover = text_of(o, "cover");
    if ((cover || other) && set_string(&song.cover_path, cover)) {
        g_clear_object(&song.cover);
        if (cover) song.cover = cover_read(cover);
    }
    lines_clear();
    JsonNode *n = json_object_get_member(o, "lyrics");
    JsonArray *a = n && JSON_NODE_HOLDS_ARRAY(n) ? json_node_get_array(n) : NULL;
    int count = a ? (int)json_array_get_length(a) : 0;
    song.lines = g_new0(Line, count + 1);
    for (int i = 0; i < count; i++) {
        JsonNode *e = json_array_get_element(a, i);
        JsonArray *pair = JSON_NODE_HOLDS_ARRAY(e) ? json_node_get_array(e) : NULL;
        if (!pair || json_array_get_length(pair) != 2) continue;
        const char *words = json_array_get_string_element(pair, 1);
        song.lines[song.count].at = json_array_get_double_element(pair, 0);
        song.lines[song.count++].text = g_strdup(words ? words : "");
    }
    if (song.count != lines_before) song.version++;
}

static void refresh_all(void) { for (GList *l = song.views; l; l = l->next) view_refresh(l->data); }

// ---------- The feed ----------

static gboolean feed_again(gpointer unused) { (void)unused; song.retry = 0; feed_begin(); return G_SOURCE_REMOVE; }

static void feed_end(void) {
    if (song.retry) { g_source_remove(song.retry); song.retry = 0; }
    if (song.stop) { g_cancellable_cancel(song.stop); g_clear_object(&song.stop); }
    if (song.feed) { g_subprocess_send_signal(song.feed, SIGTERM); g_clear_object(&song.feed); }
    song.say = NULL;                              // belonged to the process
}

static void feed_line(GObject *source, GAsyncResult *result, gpointer unused) {
    (void)unused;
    GDataInputStream *in = G_DATA_INPUT_STREAM(source);
    GError *error = NULL;
    char *line = g_data_input_stream_read_line_finish_utf8(in, result, NULL, &error);
    if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(error); g_object_unref(in); return; }   // the bar is closing
    if (!line) {                                  // the feed ended: it is started again shortly
        g_clear_error(&error);
        g_object_unref(in);
        feed_end();
        song.playing = FALSE;
        song.retry = g_timeout_add_seconds(3, feed_again, NULL);
        refresh_all();
        return;
    }
    JsonParser *parser = json_parser_new();
    if (json_parser_load_from_data(parser, line, -1, NULL)) {
        JsonNode *root = json_parser_get_root(parser);
        if (root && JSON_NODE_HOLDS_OBJECT(root)) { song_from(json_node_get_object(root)); refresh_all(); }
    }
    g_object_unref(parser);
    g_free(line);
    g_data_input_stream_read_line_async(in, G_PRIORITY_DEFAULT, song.stop, feed_line, NULL);
}

static void feed_begin(void) {
    GError *error = NULL;
    song.feed = g_subprocess_new(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error, "waybar-island", "feed", NULL);
    if (!song.feed) {
        g_warning("media island: %s", error->message);
        g_error_free(error);
        song.retry = g_timeout_add_seconds(30, feed_again, NULL);
        return;
    }
    song.say = g_subprocess_get_stdin_pipe(song.feed);
    song.stop = g_cancellable_new();
    GDataInputStream *in = g_data_input_stream_new(g_subprocess_get_stdout_pipe(song.feed));
    g_data_input_stream_read_line_async(in, G_PRIORITY_DEFAULT, song.stop, feed_line, NULL);
}

// ---------- Colours ----------

static GdkRGBA colour(View *v, const char *name, const char *otherwise) {
    GdkRGBA c;
    if (!gtk_style_context_lookup_color(gtk_widget_get_style_context(v->area), name, &c)) gdk_rgba_parse(&c, otherwise);
    return c;
}
static GdkRGBA mix(GdkRGBA a, GdkRGBA b, double t) {
    return (GdkRGBA){a.red + (b.red - a.red) * t, a.green + (b.green - a.green) * t, a.blue + (b.blue - a.blue) * t, 1};
}
static gboolean is_light(GdkRGBA c) { return 0.299 * c.red + 0.587 * c.green + 0.114 * c.blue > 0.55; }
static GdkRGBA accent_of(View *v) {                        // the feed makes it light enough for a dark bar; a light bar needs it darker
    if (!song.has_accent) return colour(v, "wb-act-bg", "#d9a987");
    return is_light(colour(v, "main-bg", "#171312")) ? mix(song.accent, (GdkRGBA){0, 0, 0, 1}, 0.45) : song.accent;
}
static void paint(cairo_t *cr, GdkRGBA c, double alpha) { cairo_set_source_rgba(cr, c.red, c.green, c.blue, alpha); }

// ---------- Text ----------

static void text_clear(Text *t) { g_clear_pointer(&t->markup, g_free); g_clear_object(&t->layout); t->width = 0; }

static void text_measure(View *v, Text *t) {
    if (t->layout || !t->markup) return;
    t->layout = gtk_widget_create_pango_layout(v->area, NULL);
    pango_layout_set_single_paragraph_mode(t->layout, TRUE);
    pango_layout_set_markup(t->layout, t->markup, -1);
    pango_layout_get_pixel_size(t->layout, &t->width, &t->height);
}

static char *title_markup(void) {
    return song.artist && *song.artist
        ? g_markup_printf_escaped("<span weight=\"600\">%s</span><span alpha=\"62%%\">   %s</span>", song.title ? song.title : "", song.artist)
        : g_markup_printf_escaped("<span weight=\"600\">%s</span>", song.title ? song.title : "");
}

static int line_at(double p) {
    int i = -1;
    while (i + 1 < song.count && song.lines[i + 1].at <= p) i++;
    return i;
}

// What the island should say now. Sets *until to the song position at which that may change (0: not by itself).
static char *wanted_text(View *v, gboolean *lyric, double *until) {
    *lyric = FALSE;
    *until = 0;
    if (!song.playing || !song.count || v->inside) return title_markup();
    double p = song_position(), title_until = p + (song.since + TITLE_FIRST - clock_now());
    int i = line_at(p);
    if (title_until > p) { *until = title_until; return title_markup(); }
    *until = i + 1 < song.count ? song.lines[i + 1].at : 0;
    if (i < 0) return title_markup();
    const char *words = song.lines[i].text;
    if (!*words || g_str_equal(words, "♪")) {
        // An instrumental part brings the title back. A short breath between two lines keeps the last line.
        double gap = (*until > 0 ? *until : song.length) - song.lines[i].at;
        int back = i;
        while (gap < 3 && back > 0 && !*song.lines[back].text) back--;
        if (gap >= 3 || !*song.lines[back].text) return title_markup();
        words = song.lines[back].text;
    }
    *lyric = TRUE;
    return g_markup_printf_escaped("<span weight=\"500\">%s</span>", words);
}

// How far a text wider than its room has moved. A lyric crosses in the time it is sung; a title goes once, slowly, and comes back.
static double pan(const Text *t, double room, double now, gboolean *moving) {
    double extra = t->width - room + 4, age = now - t->from;
    if (extra <= 4) return 0;
    if (t->lyric && t->until > t->from) {
        double time = t->until - t->from, rest = MIN(0.9, time * 0.18), f = (age - rest) / MAX(0.2, time - 2 * rest);
        if (f < 1) *moving = TRUE;
        return extra * smooth(f);
    }
    double there = extra / 34 + 0.6, wait = 2.0, stay = 1.6;
    if (age > wait + there + stay + there) return 0;
    *moving = TRUE;
    if (age < wait + there + stay) return extra * smooth((age - wait) / there);
    return extra * (1 - smooth((age - wait - there - stay) / there));
}

static void draw_text(cairo_t *cr, View *v, Text *t, double x, double room, double middle, double alpha, double now, GdkRGBA c, gboolean *moving) {
    text_measure(v, t);
    if (!t->layout || alpha <= 0.004) return;
    double shift = pan(t, room, now, moving);
    cairo_push_group(cr);
    cairo_rectangle(cr, x, 0, room, 60);
    cairo_clip(cr);
    paint(cr, c, 1);
    cairo_move_to(cr, x - shift, round(middle - t->height / 2.0));
    pango_cairo_show_layout(cr, t->layout);
    cairo_pop_group_to_source(cr);
    // The edges fade over a fixed width, and more strongly the more text is hidden there: never a hard cut.
    double edge = FADE / room, left = 1 - clampd(shift / 3, 0, 1), right = 1 - clampd((t->width - shift - room) / 3, 0, 1);
    cairo_pattern_t *mask = cairo_pattern_create_linear(x, 0, x + room, 0);
    cairo_pattern_add_color_stop_rgba(mask, 0, 0, 0, 0, alpha * left);
    cairo_pattern_add_color_stop_rgba(mask, edge, 0, 0, 0, alpha);
    cairo_pattern_add_color_stop_rgba(mask, 1 - edge, 0, 0, 0, alpha);
    cairo_pattern_add_color_stop_rgba(mask, 1, 0, 0, 0, alpha * right);
    cairo_mask(cr, mask);
    cairo_pattern_destroy(mask);
}

// ---------- Shapes ----------

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);                                // clockwise from the middle of the top edge, where the progress starts
    cairo_move_to(cr, x + w / 2, y);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}
static void square(cairo_t *cr, double cx, double cy, double half, double r) { rounded(cr, cx - half, cy - half, 2 * half, 2 * half, r); }

static void triangle(cairo_t *cr, double x, double y, double size, int way) {   // way 1: right, -1: left; slightly rounded by its outline
    cairo_move_to(cr, x - way * size * 0.42, y - size * 0.5);
    cairo_line_to(cr, x + way * size * 0.48, y);
    cairo_line_to(cr, x - way * size * 0.42, y + size * 0.5);
    cairo_close_path(cr);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_width(cr, 1.2);
    cairo_fill_preserve(cr);
    cairo_stroke(cr);
}
static void play_or_pause(cairo_t *cr, double x, double y, double size, gboolean pause) {
    if (!pause) { triangle(cr, x + 0.5, y, size, 1); return; }
    double w = size * 0.28;
    cairo_rectangle(cr, x - size * 0.42, y - size / 2, w, size);
    cairo_rectangle(cr, x + size * 0.42 - w, y - size / 2, w, size);
    cairo_fill(cr);
}
static void skip(cairo_t *cr, double x, double y, double size, int way) {
    triangle(cr, x - way * 0.8, y, size, way);
    cairo_rectangle(cr, x + way * size * 0.52 - 0.8, y - size / 2 - 0.4, 1.6, size + 0.8);
    cairo_fill(cr);
}
static void heart(cairo_t *cr, double x, double y, double size) {
    double r = size / 2;
    cairo_move_to(cr, x, y + r * 0.95);
    cairo_curve_to(cr, x - r * 1.9, y - r * 0.25, x - r * 0.85, y - r * 1.45, x, y - r * 0.42);
    cairo_curve_to(cr, x + r * 0.85, y - r * 1.45, x + r * 1.9, y - r * 0.25, x, y + r * 0.95);
    cairo_close_path(cr);
    cairo_fill(cr);
}
static double text_room(View *v, double hover) {           // what the heart or the controls leave for the text
    return v->width - TEXT_LEFT - TEXT_RIGHT - (song.liked ? HEART * (1 - smooth(hover)) : 0) - (CONTROLS - TEXT_RIGHT + 8) * smooth(hover);
}
static double control_x(int which, double right) { return right - 14 - (ON_NEXT - which) * 25; }

// ---------- Drawing ----------

static gboolean draw(GtkWidget *area, cairo_t *cr, gpointer data) {
    View *v = data;
    double now = clock_now(), W = gtk_widget_get_allocated_width(area), H = gtk_widget_get_allocated_height(area), cy = H / 2;
    double grown = ease_out(v->shown), w = PILL + (v->width - PILL) * grown, x = W - w, y = cy - PILL / 2.0;
    gboolean moving = FALSE;
    if (v->shown <= 0) return FALSE;
    int corner = 9;                                // as style.css rounds the other pills
    gtk_style_context_get(gtk_widget_get_style_context(area), gtk_widget_get_state_flags(area), "border-radius", &corner, NULL);
    double cover = MAX(corner - 5, 4), turn = cover + 2;
    GdkRGBA back = colour(v, "main-bg", "#171312"), front = colour(v, "main-fg", "#faf5f1"), accent = accent_of(v);

    cairo_push_group(cr);
    rounded(cr, x, y, w, PILL, corner);
    cairo_clip_preserve(cr);
    paint(cr, back, 1);
    cairo_fill(cr);
    cairo_pattern_t *glow = cairo_pattern_create_linear(x, 0, x + w * 0.75, 0);      // the cover's colour spills into the pill
    cairo_pattern_add_color_stop_rgba(glow, 0, accent.red, accent.green, accent.blue, 0.10 + 0.20 * v->alive);
    cairo_pattern_add_color_stop_rgba(glow, 1, accent.red, accent.green, accent.blue, 0.02);
    cairo_set_source(cr, glow);
    cairo_paint(cr);
    cairo_pattern_destroy(glow);

    // The cover
    double cx = x + PILL / 2.0;
    cairo_save(cr);
    square(cr, cx, cy, COVER / 2.0, cover);
    cairo_clip(cr);
    if (song.cover) {
        double s = (double)COVER / gdk_pixbuf_get_width(song.cover);
        cairo_translate(cr, cx - COVER / 2.0, cy - COVER / 2.0);
        cairo_scale(cr, s, s);
        gdk_cairo_set_source_pixbuf(cr, song.cover, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
        cairo_paint(cr);
    } else {
        paint(cr, mix(back, accent, 0.35), 1);
        cairo_paint(cr);
    }
    cairo_restore(cr);
    double veil = MAX(0.62 * (1 - v->alive), 0.62 * smooth(v->hover));
    if (!song.cover) veil = 1;
    if (veil > 0.01) {                             // a play or pause sign over the darkened cover
        square(cr, cx, cy, COVER / 2.0, cover);
        paint(cr, back, song.cover ? veil : 0);
        cairo_fill(cr);
        cairo_push_group(cr);
        paint(cr, front, 1);
        play_or_pause(cr, cx, cy, 8.5, song.playing);
        cairo_pop_group_to_source(cr);
        cairo_paint_with_alpha(cr, clampd(veil / 0.62, 0, 1));
    }

    // The progress, around the cover
    cairo_set_line_width(cr, 1.6);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    paint(cr, front, 0.13);
    square(cr, cx, cy, RING, turn);
    cairo_stroke(cr);
    if (song.length > 0) {
        paint(cr, mix(accent, front, 0.12), 0.45 + 0.55 * v->alive);
        double round = 8 * (RING - turn) + 2 * G_PI * turn, dash[2] = {round * clampd(song_position() / song.length, 0.004, 1), round};
        cairo_set_dash(cr, dash, 2, 0);
        square(cr, cx, cy, RING, turn);
        cairo_stroke(cr);
        cairo_set_dash(cr, NULL, 0, 0);
    }

    // The text
    double left = x + TEXT_LEFT, room = text_room(v, v->hover) - (v->width - w);
    double glide = ease_out((now - v->now.from) / GLIDE), strength = 0.62 + 0.38 * v->alive;
    if (glide < 1) moving = TRUE;
    if (room > 40) {
        GdkRGBA sung = mix(front, accent, 0.30);
        if (glide < 1) draw_text(cr, v, &v->before, left, room, cy - 11 * glide, (1 - glide) * (1 - glide) * strength, now, v->before.lyric ? sung : front, &moving);
        draw_text(cr, v, &v->now, left, room, cy + 11 * (1 - glide), glide * strength, now, v->now.lyric ? sung : front, &moving);
    }

    if (song.liked && v->hover < 0.99) {
        paint(cr, colour(v, "loved", "#ff6b81"), (1 - smooth(v->hover)) * strength);
        heart(cr, x + w - TEXT_RIGHT - 4.5, cy + 0.5, 9);
    }

    // The controls
    if (v->hover > 0.01) {
        double slide = 10 * (1 - smooth(v->hover));
        cairo_push_group(cr);
        for (int b = ON_PREVIOUS; b <= ON_NEXT; b++) {
            double bx = control_x(b, x + w) + slide;
            if (v->over == b) { paint(cr, accent, 0.24); square(cr, bx, cy, 11, cover); cairo_fill(cr); }
            paint(cr, v->over == b ? mix(front, accent, 0.25) : front, v->over == b ? 1 : 0.82);
            skip(cr, bx, cy, 8, b == ON_NEXT ? 1 : -1);
        }
        cairo_pop_group_to_source(cr);
        cairo_paint_with_alpha(cr, smooth(v->hover));
    }
    cairo_reset_clip(cr);
    rounded(cr, x + 0.5, y + 0.5, w - 1, PILL - 1, corner - 0.5);
    cairo_set_line_width(cr, 1);
    paint(cr, mix(front, accent, 0.5), 0.10 + 0.08 * v->alive);
    cairo_stroke(cr);
    cairo_pop_group_to_source(cr);
    cairo_paint_with_alpha(cr, clampd(v->shown * 2, 0, 1));

    return FALSE;
}

// ---------- Moving ----------

static gboolean towards(double *value, double target, double dt, double speed) {      // true while it still moves
    *value += (target - *value) * (1 - exp(-dt * speed));
    if (fabs(target - *value) < 0.004) *value = target;
    return *value != target;
}

static gboolean text_moves(View *v, double now) {
    gboolean moving = now - v->now.from < GLIDE;
    double room = text_room(v, v->hover);
    text_measure(v, &v->now);
    pan(&v->now, room, now, &moving);
    return moving;
}

// ---------- The balance of the bar ----------

static void look_around(GtkWidget *w, gpointer data) {
    View *v = data;
    GtkStyleContext *c = gtk_widget_get_style_context(w);
    if (gtk_style_context_has_class(c, "modules-left")) v->left = w;
    else if (gtk_style_context_has_class(c, "modules-right")) v->right = w;
    else if (gtk_style_context_has_class(c, "modules-center")) v->middle = w;
    if (GTK_IS_LABEL(w))                                    // the name of the window is a label in a box called "window", beside its icon
        for (GtkWidget *up = w; up && !gtk_widget_is_toplevel(up); up = gtk_widget_get_parent(up))
            if (!strcmp(gtk_widget_get_name(up), "window")) { v->name = w; break; }
    if (GTK_IS_CONTAINER(w)) gtk_container_forall(GTK_CONTAINER(w), look_around, v);
}
static int natural(GtkWidget *w) { int least, best = 0; if (w) gtk_widget_get_preferred_width(w, &least, &best); return best; }

static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int text_need(View *v) {                            // room for the title and for nine of ten lines of the lyrics; the others pan
    if (v->measured == song.version) return v->need;
    char *title = title_markup();
    PangoLayout *l = gtk_widget_create_pango_layout(v->area, NULL);
    int widest, *widths = g_new0(int, song.count + 1);
    pango_layout_set_single_paragraph_mode(l, TRUE);
    pango_layout_set_markup(l, title, -1);
    pango_layout_get_pixel_size(l, &widest, NULL);
    for (int i = 0; i < song.count; i++) {
        char *words = g_markup_printf_escaped("<span weight=\"500\">%s</span>", song.lines[i].text);
        pango_layout_set_markup(l, words, -1);
        pango_layout_get_pixel_size(l, &widths[i], NULL);
        g_free(words);
    }
    qsort(widths, song.count, sizeof(int), by_size);
    if (song.count) widest = MAX(widest, widths[(song.count - 1) * 9 / 10]);
    g_free(widths);
    g_object_unref(l);
    g_free(title);
    v->measured = song.version;
    return v->need = TEXT_LEFT + widest + 6 + HEART + TEXT_RIGHT;
}

static void ask_room(View *v) {                            // sizes change in one step, never on every frame (Waybar #4998); only the drawing glides
    int want = song.on || v->shown > 0 ? v->target : 1;
    if (want == v->asked) return;
    v->asked = want;
    gtk_widget_set_size_request(v->area, want, PILL);
}

static void balance(View *v) {
    GtkWidget *top = gtk_widget_get_toplevel(v->area);
    if (!gtk_widget_is_toplevel(top) || !gtk_widget_get_mapped(v->area)) return;
    if (v->inside && v->shown > 0) return;                 // never move a button away from under the pointer
    v->left = v->right = v->middle = v->name = NULL;       // Waybar may have replaced them
    look_around(top, v);
    if (v->name) {
        int letters = song.on && !song.idle ? TITLE_BUSY : TITLE_FREE;
        if (gtk_label_get_max_width_chars(GTK_LABEL(v->name)) != letters) gtk_label_set_max_width_chars(GTK_LABEL(v->name), letters);
    }
    if (!song.on || !v->left || !v->right) return;
    int others = natural(v->right) - v->asked, even = natural(v->left) - others;
    int most = MIN(even + LONGER, gtk_widget_get_allocated_width(top) / 2 - natural(v->middle) / 2 - others - 24);
    int need = text_need(v), want = song.idle ? MIN(need, SHORT) : CLAMP(need > even + 40 ? need : even, 160, MAX(most, 160));      // for a word more, balance matters more
    if (abs(want - v->target) >= 8) v->target = want;      // a digit more on the left is no reason to move
    if (v->shown <= 0) v->width = v->target;
    if (v->target > v->asked) ask_room(v);
}

static gboolean frame(GtkWidget *area, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    View *v = data;
    double now = clock_now(), dt = clampd(now - v->frame, 0, 0.05);
    v->frame = now;
    gboolean moving = FALSE;
    if (song.on) moving |= v->shown < 1, v->shown = MIN(1, v->shown + dt / 0.42);
    else moving |= v->shown > 0, v->shown = MAX(0, v->shown - dt / 0.28);
    moving |= towards(&v->hover, v->inside && song.on, dt, 16);
    moving |= towards(&v->alive, song.playing, dt, 9);
    moving |= towards(&v->width, v->target, dt, 13);
    moving |= text_moves(v, now);
    gtk_widget_queue_draw(area);
    if (moving) return G_SOURCE_CONTINUE;
    ask_room(v);                                   // it got shorter, or it left: give the rest back in one step
    v->tick = 0;
    return G_SOURCE_REMOVE;
}

static void move(View *v) {
    if (v->tick) return;
    v->frame = clock_now();
    v->tick = gtk_widget_add_tick_callback(v->area, frame, v, NULL);
}

static gboolean time_passed(gpointer data) { View *v = data; v->timer = 0; view_refresh(v); return G_SOURCE_REMOVE; }

static void view_refresh(View *v) {
    double now = clock_now();
    if (song.on) {
        gboolean lyric;
        double until;
        char *markup = wanted_text(v, &lyric, &until);
        if (g_strcmp0(markup, v->now.markup)) {
            text_clear(&v->before);
            v->before = v->now;
            v->now = (Text){.markup = markup, .lyric = lyric, .from = now};
        } else g_free(markup);
        v->now.until = until > 0 ? now + (until - song_position()) : 0;

        // Wake up for the next line, or for the next visible step of the ring, whichever comes first.
        if (v->timer) { g_source_remove(v->timer); v->timer = 0; }
        if (song.playing) {
            double wait = v->inside ? 1 : clampd(song.length / 170, 0.5, 4);
            if (until > 0) wait = MIN(wait, until - song_position());
            v->timer = g_timeout_add((guint)(clampd(wait, 0.01, 4) * 1000) + 4, time_passed, v);
        }
    }
    if (!gtk_widget_get_visible(v->area)) return;
    balance(v);
    if (v->shown != (song.on ? 1 : 0) || v->alive != song.playing || v->hover != (v->inside && song.on) || v->width != v->target || text_moves(v, now)) move(v);
    else gtk_widget_queue_draw(v->area);
}

// ---------- The pointer ----------

static int place(View *v, double x) {
    x -= gtk_widget_get_allocated_width(v->area) - v->width;                      // while it glides it is shorter than its room
    if (x < TEXT_LEFT - 4) return ON_COVER;
    double right = v->width;
    for (int b = ON_PREVIOUS; b <= ON_NEXT; b++) if (fabs(x - control_x(b, right)) <= 12.5) return b;
    return ON_TEXT;
}
static gboolean moved(GtkWidget *area, GdkEventMotion *e, gpointer data) {
    View *v = data;
    int over = place(v, e->x);
    if (over != v->over) { v->over = over; gtk_widget_queue_draw(area); }
    return FALSE;
}
static gboolean crossed(GtkWidget *area, GdkEventCrossing *e, gpointer data) {
    (void)area;
    View *v = data;
    v->inside = e->type == GDK_ENTER_NOTIFY;
    v->over = v->inside ? place(v, e->x) : NOWHERE;
    view_refresh(v);
    return FALSE;
}
static gboolean pressed(GtkWidget *area, GdkEventButton *e, gpointer data) {
    (void)area;
    if (e->type != GDK_BUTTON_PRESS) return TRUE;             // the second half of a double click
    int where = place(data, e->x);
    if (e->button == 2 || (e->button == 1 && where == ON_COVER)) tell("toggle");
    else if (e->button == 1 && where == ON_PREVIOUS) tell("previous");
    else if (e->button == 1 && where == ON_NEXT) tell("next");
    else if (e->button == 1) tell("focus");
    return TRUE;
}
static gboolean scrolled(GtkWidget *area, GdkEventScroll *e, gpointer data) {
    (void)area;
    View *v = data;
    double dx, dy;
    if (e->direction == GDK_SCROLL_SMOOTH && gdk_event_get_scroll_deltas((GdkEvent *)e, &dx, &dy)) v->scroll += dx - dy;
    else if (e->direction == GDK_SCROLL_UP) v->scroll += 1;
    else if (e->direction == GDK_SCROLL_DOWN) v->scroll -= 1;
    if (fabs(v->scroll) >= 1) { tell(v->scroll > 0 ? "seek 5" : "seek -5"); v->scroll = 0; }
    return TRUE;
}
static void restyled(GtkWidget *area, gpointer data) {        // another font or wallpaper: measure the text again
    View *v = data;
    g_clear_object(&v->now.layout);
    g_clear_object(&v->before.layout);
    gtk_widget_queue_draw(area);
}

// ---------- Coming and going ----------

void *wbcffi_init(const wbcffi_init_info *info, const wbcffi_config_entry *config, size_t count) {
    (void)config; (void)count;
    if (g_getenv("BAR_PLAIN")) return NULL;                   // see waybar-start: the bar kept dying
    View *v = g_new0(View, 1);
    v->area = gtk_drawing_area_new();
    gtk_widget_set_name(v->area, "island");
    v->width = v->target = v->asked = WIDTH;
    v->measured = -1;
    gtk_widget_set_size_request(v->area, WIDTH, PILL);
    gtk_widget_show(v->area);
    gtk_widget_add_events(v->area, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(v->area, "draw", G_CALLBACK(draw), v);
    g_signal_connect(v->area, "motion-notify-event", G_CALLBACK(moved), v);
    g_signal_connect(v->area, "enter-notify-event", G_CALLBACK(crossed), v);
    g_signal_connect(v->area, "leave-notify-event", G_CALLBACK(crossed), v);
    g_signal_connect(v->area, "button-press-event", G_CALLBACK(pressed), v);
    g_signal_connect(v->area, "scroll-event", G_CALLBACK(scrolled), v);
    g_signal_connect(v->area, "style-updated", G_CALLBACK(restyled), v);
    gtk_container_add(info->get_root_widget(info->obj), v->area);
    song.views = g_list_prepend(song.views, v);
    if (song.users++ == 0) {                      // what was on when the bar was last here, until the feed speaks: so a restart shows no gap
        char *path = g_build_filename(g_get_user_runtime_dir(), "waybar-island.json", NULL);
        JsonParser *parser = json_parser_new();
        JsonNode *root = json_parser_load_from_file(parser, path, NULL) ? json_parser_get_root(parser) : NULL;
        if (root && JSON_NODE_HOLDS_OBJECT(root)) song_from(json_node_get_object(root));
        g_object_unref(parser); g_free(path);
        feed_begin();
    }
    view_refresh(v);
    return v;
}

void wbcffi_deinit(void *instance) {
    View *v = instance;
    song.views = g_list_remove(song.views, v);
    if (v->timer) g_source_remove(v->timer);
    if (v->tick) gtk_widget_remove_tick_callback(v->area, v->tick);
    g_signal_handlers_disconnect_by_data(v->area, v);
    gtk_widget_destroy(v->area);
    text_clear(&v->now);
    text_clear(&v->before);
    g_free(v);
    if (--song.users > 0) return;
    feed_end();
    lines_clear();
    g_clear_object(&song.cover);
    g_clear_pointer(&song.title, g_free);
    g_clear_pointer(&song.artist, g_free);
    g_clear_pointer(&song.album, g_free);
    g_clear_pointer(&song.cover_path, g_free);
    song.on = song.playing = song.has_accent = FALSE;
}
