#include <nautilus-extension.h>
#include <string.h>
#include "formats.h"

typedef struct { GObject parent; } SevenZipMenu;
typedef struct { GObjectClass parent; } SevenZipMenuClass;

static void provider_init(NautilusMenuProviderInterface *iface);
G_DEFINE_DYNAMIC_TYPE_EXTENDED(SevenZipMenu, seven_zip_menu, G_TYPE_OBJECT, 0,
    G_IMPLEMENT_INTERFACE_DYNAMIC(NAUTILUS_TYPE_MENU_PROVIDER, provider_init))

static void seven_zip_menu_init(SevenZipMenu *self) { (void) self; }
static void seven_zip_menu_class_init(SevenZipMenuClass *klass) { (void) klass; }
static void seven_zip_menu_class_finalize(SevenZipMenuClass *klass) { (void) klass; }

static gboolean is_archive(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot)
        for (const char *const *p = archive_suffixes; *p; ++p)
            if (g_ascii_strcasecmp(dot + 1, *p) == 0)
                return TRUE;
    return FALSE;
}

static void activate(NautilusMenuItem *item, gpointer unused)
{
    (void) unused;
    char **argv = g_object_get_data(G_OBJECT(item), "argv");
    g_autoptr(GError) error = NULL;
    if (!g_spawn_async(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error))
        g_warning("7-Zip Desktop: %s", error->message);
}

static void add_action(NautilusMenu *menu, const char *id, const char *label,
                       const char *mode, gboolean quick, GPtrArray *paths)
{
    NautilusMenuItem *item = nautilus_menu_item_new(id, label, NULL, "7zip-desktop");
    // Own the arguments until activation; no shell interpolation or blocking I/O.
    char **argv = g_new0(char *, paths->len + 5);
    guint n = 0;
    argv[n++] = g_strdup("/usr/bin/7zip-desktop");
    argv[n++] = g_strdup(mode);
    if (quick) argv[n++] = g_strdup("--quick");
    argv[n++] = g_strdup("--");
    for (guint i = 0; i < paths->len; ++i)
        argv[n++] = g_strdup(g_ptr_array_index(paths, i));
    g_object_set_data_full(G_OBJECT(item), "argv", argv, (GDestroyNotify) g_strfreev);
    g_signal_connect(item, "activate", G_CALLBACK(activate), NULL);
    nautilus_menu_append_item(menu, item);
}

static GList *file_items(NautilusMenuProvider *provider, GList *files)
{
    (void) provider;
    if (!files) return NULL;
    g_autoptr(GPtrArray) paths = g_ptr_array_new_with_free_func(g_free);
    gboolean archives = TRUE;
    for (GList *it = files; it; it = it->next) {
        g_autoptr(GFile) file = nautilus_file_info_get_location(it->data);
        if (!file || !g_file_is_native(file)) return NULL;
        char *path = g_file_get_path(file);
        if (!path) return NULL;
        g_ptr_array_add(paths, path);
        if (nautilus_file_info_is_directory(it->data) || !is_archive(path)) archives = FALSE;
    }
    NautilusMenu *menu = nautilus_menu_new();
    if (archives) {
        add_action(menu, "SevenZip::Unpack", "解压到同名文件夹", "--extract", TRUE, paths);
        add_action(menu, "SevenZip::Extract", "解压到…", "--extract", FALSE, paths);
        add_action(menu, "SevenZip::Test", "测试压缩包", "--test", TRUE, paths);
    }
    add_action(menu, "SevenZip::Create", "添加到压缩包…", "--compress", FALSE, paths);
    add_action(menu, "SevenZip::Pack", "快速压缩为 7z", "--compress", TRUE, paths);
    NautilusMenuItem *root = nautilus_menu_item_new("SevenZip::Menu", "7-Zip", NULL, "7zip-desktop");
    nautilus_menu_item_set_submenu(root, menu);
    return g_list_prepend(NULL, root);
}

static void provider_init(NautilusMenuProviderInterface *iface)
{
    iface->get_file_items = file_items;
}

void nautilus_module_initialize(GTypeModule *module)
{
    seven_zip_menu_register_type(module);
}

void nautilus_module_shutdown(void) {}

void nautilus_module_list_types(const GType **types, int *num_types)
{
    static GType type;
    type = seven_zip_menu_get_type();
    *types = &type;
    *num_types = 1;
}
