// Test helper: send key events to an X window.
//   sendkeys <window-id> "d c" "w 800" "u c" ...
//   d <key> = key down   u <key> = key up   w <ms> = wait
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <window-id> cmd...\n", argv[0]); return 2; }
    Display *d = XOpenDisplay(NULL);
    if (!d) return 1;
    Window w = (Window)strtoul(argv[1], NULL, 0);
    for (int i = 2; i < argc; i++) {
        char op; char arg[32] = {0};
        if (sscanf(argv[i], "%c %31s", &op, arg) < 2) continue;
        if (op == 'w') { XFlush(d); usleep(atoi(arg) * 1000); continue; }
        XKeyEvent e; memset(&e, 0, sizeof e);
        e.type = op == 'd' ? KeyPress : KeyRelease;
        e.display = d; e.window = w; e.root = DefaultRootWindow(d); e.subwindow = None;
        e.same_screen = True;
        e.keycode = XKeysymToKeycode(d, XStringToKeysym(arg));
        XSendEvent(d, w, True, op == 'd' ? KeyPressMask : KeyReleaseMask, (XEvent *)&e);
        XFlush(d);
    }
    XCloseDisplay(d);
    return 0;
}
