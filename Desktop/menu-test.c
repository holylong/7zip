/* Exercise the real Nautilus provider without running or restarting Files. */
#include <nautilus-extension.h>
#include <gmodule.h>

typedef struct { GObject parent; GFile *file; gboolean directory; } TestFile;
typedef GObjectClass TestFileClass;

static GFile *get_location(NautilusFileInfo *file)
{
    return g_object_ref(((TestFile *) file)->file);
}

static gboolean is_directory(NautilusFileInfo *file)
{
    return ((TestFile *) file)->directory;
}

static void file_iface_init(NautilusFileInfoInterface *iface)
{
    iface->get_location = get_location;
    iface->is_directory = is_directory;
}

G_DEFINE_TYPE_WITH_CODE(TestFile, test_file, G_TYPE_OBJECT,
                        G_IMPLEMENT_INTERFACE(NAUTILUS_TYPE_FILE_INFO, file_iface_init))
static void test_file_init(TestFile *file) { (void) file; }
static void test_file_class_init(TestFileClass *klass) { (void) klass; }

typedef GTypeModule TestModule;
typedef GTypeModuleClass TestModuleClass;
G_DEFINE_TYPE(TestModule, test_module, G_TYPE_TYPE_MODULE)
static gboolean load(GTypeModule *module) { (void) module; return TRUE; }
static void test_module_init(TestModule *module) { (void) module; }
static void test_module_class_init(TestModuleClass *klass) { klass->load = load; }

static void check_menu(NautilusMenuProvider *provider, GList *files, gboolean archives)
{
    GList *items = nautilus_menu_provider_get_file_items(provider, files);
    g_assert_cmpuint(g_list_length(items), ==, 1);
    g_autoptr(NautilusMenu) menu = NULL;
    g_object_get(items->data, "menu", &menu, NULL);
    GList *actions = nautilus_menu_get_items(menu);
    nautilus_menu_item_list_free(items);
    g_assert_cmpuint(g_list_length(actions), ==, archives ? 5 : 2);
    const char *modes[] = {"--extract", "--extract", "--test", "--compress", "--compress"};
    guint i = archives ? 0 : 3;
    for (GList *it = actions; it; it = it->next, ++i) {
        char **argv = g_object_get_data(it->data, "argv");
        g_assert_cmpstr(argv[0], ==, "/usr/bin/7zip-desktop");
        g_assert_cmpstr(argv[1], ==, modes[i]);
        guint n = 2;
        if (i != 1 && i != 3) g_assert_cmpstr(argv[n++], ==, "--quick");
        g_assert_cmpstr(argv[n++], ==, "--");
        for (GList *item = files; item; item = item->next) {
            g_autofree char *path = g_file_get_path(((TestFile *) item->data)->file);
            g_assert_cmpstr(argv[n++], ==, path);
        }
        g_assert_null(argv[n]);
    }
    nautilus_menu_item_list_free(actions);
}

int main(int argc, char **argv)
{
    g_assert_cmpint(argc, ==, 2);
    GModule *lib = g_module_open(argv[1], G_MODULE_BIND_LOCAL);
    g_assert_nonnull(lib);
    void (*initialize)(GTypeModule *);
    void (*list_types)(const GType **, int *);
    g_assert_true(g_module_symbol(lib, "nautilus_module_initialize", (gpointer *) &initialize));
    g_assert_true(g_module_symbol(lib, "nautilus_module_list_types", (gpointer *) &list_types));
    GTypeModule *module = g_object_new(test_module_get_type(), NULL);
    g_assert_true(g_type_module_use(module));
    initialize(module);
    int count;
    const GType *types;
    list_types(&types, &count);
    g_assert_cmpint(count, ==, 1);
    g_autoptr(NautilusMenuProvider) provider = g_object_new(types[0], NULL);
    g_assert_true(NAUTILUS_IS_MENU_PROVIDER(provider));
    TestFile *first = g_object_new(test_file_get_type(), NULL);
    TestFile *second = g_object_new(test_file_get_type(), NULL);
    first->file = g_file_new_for_path("/tmp/项目 ; 01.ZIP");
    second->file = g_file_new_for_path("/tmp/-另一个文件.7z");
    GList *files = g_list_append(NULL, first);
    check_menu(provider, files, TRUE);
    files = g_list_append(files, second);
    check_menu(provider, files, TRUE);
    second->directory = TRUE;
    check_menu(provider, files, FALSE);
    g_object_unref(second->file);
    second->directory = FALSE;
    second->file = g_file_new_for_path("/tmp/普通文件.txt");
    check_menu(provider, files, FALSE);
    g_object_unref(second->file);
    second->file = g_file_new_for_uri("sftp://example.invalid/名字.zip");
    g_assert_null(nautilus_menu_provider_get_file_items(provider, files));
    g_object_unref(first->file);
    g_object_unref(second->file);
    g_list_free_full(files, g_object_unref);
    return 0;
}
