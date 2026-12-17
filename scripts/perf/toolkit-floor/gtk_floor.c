/* The least a GTK 4 chat window costs at rest: a header bar, 200 wrapped paragraphs in a
 * scrolled column, and an entry. Built and run by toolkit-floor.py; opens a window, so only
 * ever inside a private virtual compositor. */
#include <gtk/gtk.h>

static void activate(GtkApplication *app, gpointer user_data) {
    GtkWidget *win = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(win), "toolkit floor");
    gtk_window_set_default_size(GTK_WINDOW(win), 1100, 800);

    GtkWidget *column = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    for (int i = 0; i < 200; i++) {
        char *text = g_strdup_printf(
            "%d. The adapter is in and its tests pass. One step needs you before I go on: "
            "the rules file every agent reads is outside the worktree.", i + 1);
        GtkWidget *label = gtk_label_new(text);
        gtk_label_set_wrap(GTK_LABEL(label), TRUE);
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_label_set_selectable(GTK_LABEL(label), TRUE);
        gtk_box_append(GTK_BOX(column), label);
        g_free(text);
    }
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), column);
    gtk_widget_set_vexpand(scroll, TRUE);

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_append(GTK_BOX(page), scroll);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Describe a task or ask a question");
    gtk_box_append(GTK_BOX(page), entry);

    gtk_window_set_child(GTK_WINDOW(win), page);
    gtk_window_present(GTK_WINDOW(win));
}

int main(int argc, char **argv) {
    GtkApplication *app = gtk_application_new("dev.relay.toolkitfloor", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
