/* See LICENSE file for copyright and license details. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/Xresource.h>
#include <X11/keysym.h>
#include <X11/Xft/Xft.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdarg.h>
#include <poll.h>
#include <sys/wait.h>

/* appearance */
enum {
	ColBg, ColFg, ColSelBg, ColSelFg, ColHoverBg,
	ColLast
};

enum { ActionShutdown, ActionReboot, ActionLock, ActionLast };

#define LENGTH(x) (sizeof(x) / sizeof((x)[0]))

#include "config.h"

static void die(const char *, ...);
static void xftcolor(const char *, XftColor *);
static void load_xresources(void);
static void setup_x11(void);
static void button_rect(int, int *, int *, int *, int *);
static void draw(void);
static int action_at_pos(int, int);
static void start_countdown(int);
static void cancel_countdown(void);
static void execute_action(int);
static void handle(XEvent *);
static void run(void);

static Display *dpy;
static Window win;
static GC gc;
static XftDraw *xftdraw;
static XftFont *xftfont;
static XftColor xftclr[ColLast];
static int screen, win_w, win_h;
static Atom wm_delete_window;

static int running = 1;
static int countdown_active = 0;
static int selected_action = -1;
static int hover_action = -1;
static int countdown_remaining = 0;
static unsigned int countdown_sec_local;

static void
die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\n");
	exit(1);
}

static void
xftcolor(const char *name, XftColor *c)
{
	if (!XftColorAllocName(dpy, DefaultVisual(dpy, screen),
	                       DefaultColormap(dpy, screen), name, c))
		die("sysmenu: cannot allocate color '%s'", name);
}

static void
load_xresources(void)
{
	char *xrm;
	XrmDatabase db;
	XrmInitialize();
	if ((xrm = XResourceManagerString(dpy)) && (db = XrmGetStringDatabase(xrm))) {
		struct {
			const char *name;
			const char **val;
		} tbl[] = {
			{ "sysmenu.font",              &font },
			{ "sysmenu.background",        &colors[ColBg] },
			{ "sysmenu.foreground",        &colors[ColFg] },
			{ "sysmenu.backgroundSelected", &colors[ColSelBg] },
			{ "sysmenu.foregroundSelected", &colors[ColSelFg] },
			{ "sysmenu.backgroundHover",   &colors[ColHoverBg] },
		};
		struct {
			const char *name;
			unsigned int *val;
		} numtbl[] = {
			{ "sysmenu.countdown", &countdown_sec_local },
		};
		char *type;
		XrmValue v;
		for (int i = 0; i < LENGTH(tbl); i++) {
			if (XrmGetResource(db, tbl[i].name, "*", &type, &v) == True
			    && v.addr && type && !strncmp("String", type, 64))
				*tbl[i].val = strdup(v.addr);
		}
		for (int i = 0; i < LENGTH(numtbl); i++) {
			if (XrmGetResource(db, numtbl[i].name, "*", &type, &v) == True
			    && v.addr && type && !strncmp("String", type, 64))
				*numtbl[i].val = atoi(v.addr);
		}
		XrmDestroyDatabase(db);
	}
	if (countdown_sec_local < 1)
		countdown_sec_local = 5;
}

static void
setup_x11(void)
{
	XSetWindowAttributes wa;
	XSizeHints sh;
	int sw, sh_h;

	dpy = XOpenDisplay(NULL);
	if (!dpy)
		die("sysmenu: cannot open display");

	screen = DefaultScreen(dpy);
	sw = DisplayWidth(dpy, screen);
	sh_h = DisplayHeight(dpy, screen);
	win_w = WIN_W;
	win_h = WIN_H;

	countdown_sec_local = countdown_sec;

	wa.background_pixel = 0;
	wa.border_pixel = 0;
	wa.event_mask = ExposureMask | ButtonPressMask | PointerMotionMask |
	                KeyPressMask | StructureNotifyMask;

	win = XCreateWindow(dpy, RootWindow(dpy, screen),
	                    (sw - win_w) / 2, (sh_h - win_h) / 2,
	                    win_w, win_h, 0,
	                    DefaultDepth(dpy, screen), InputOutput,
	                    DefaultVisual(dpy, screen),
	                    CWBackPixel | CWBorderPixel | CWEventMask, &wa);

	XStoreName(dpy, win, "sysmenu");
	{
		char class[] = "sysmenu\0Sysmenu";
		XSetClassHint(dpy, win, &(XClassHint){.res_name = class, .res_class = class + 8});
	}

	wm_delete_window = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(dpy, win, &wm_delete_window, 1);

	sh.flags = PPosition | PSize | PMinSize | PMaxSize;
	sh.x = (sw - win_w) / 2;
	sh.y = (sh_h - win_h) / 2;
	sh.width = win_w;
	sh.height = win_h;
	sh.min_width = win_w;
	sh.min_height = win_h;
	sh.max_width = win_w;
	sh.max_height = win_h;
	XSetWMNormalHints(dpy, win, &sh);

	gc = XCreateGC(dpy, RootWindow(dpy, screen), 0, NULL);

	load_xresources();

	xftfont = XftFontOpenName(dpy, screen, font);
	if (!xftfont)
		die("sysmenu: cannot open font '%s'", font);

	xftdraw = XftDrawCreate(dpy, win, DefaultVisual(dpy, screen),
	                        DefaultColormap(dpy, screen));
	if (!xftdraw)
		die("sysmenu: cannot create Xft drawable");

	xftcolor(colors[ColBg], &xftclr[ColBg]);
	xftcolor(colors[ColFg], &xftclr[ColFg]);
	xftcolor(colors[ColSelBg], &xftclr[ColSelBg]);
	xftcolor(colors[ColSelFg], &xftclr[ColSelFg]);
	xftcolor(colors[ColHoverBg], &xftclr[ColHoverBg]);

	XMapWindow(dpy, win);
	XSync(dpy, False);
}

static void
button_rect(int action, int *rx, int *ry, int *rw, int *rh)
{
	int bw = 160, bh = 38, gap = 8;
	int total_h = ActionLast * bh + (ActionLast - 1) * gap;
	int start_x = (win_w - bw) / 2;
	int start_y = (win_h - total_h) / 2;
	*rx = start_x;
	*rw = bw;
	*rh = bh;
	*ry = start_y + action * (bh + gap);
}

static void
draw(void)
{
	XGlyphInfo ext;
	char buf[64];
	int x, y, w, h, text_x, text_y;

	XftDrawRect(xftdraw, &xftclr[ColBg], 0, 0, win_w, win_h);

	for (int i = 0; i < ActionLast; i++) {
		button_rect(i, &x, &y, &w, &h);

		XftColor *bg;
		if (countdown_active && i == selected_action)
			bg = &xftclr[ColSelBg];
		else if (!countdown_active && i == hover_action)
			bg = &xftclr[ColHoverBg];
		else
			bg = &xftclr[ColBg];
		XftDrawRect(xftdraw, bg, x, y, w, h);

		XftTextExtentsUtf8(dpy, xftfont, (XftChar8 *)labels[i],
		                   strlen(labels[i]), &ext);
		text_x = x + (w - ext.xOff) / 2;
		text_y = y + (h + xftfont->ascent - xftfont->descent) / 2;

		XftColor *fg = (countdown_active && i == selected_action)
		               ? &xftclr[ColSelFg] : &xftclr[ColFg];
		XftDrawStringUtf8(xftdraw, fg, xftfont, text_x, text_y,
		                  (XftChar8 *)labels[i], strlen(labels[i]));
	}

	if (countdown_active && selected_action >= 0) {
		snprintf(buf, sizeof(buf), "%s in %d...",
		         countdown_msgs[selected_action], countdown_remaining);
		XftTextExtentsUtf8(dpy, xftfont, (XftChar8 *)buf, strlen(buf), &ext);
		text_x = (win_w - ext.xOff) / 2;
		text_y = y + h + 40 + xftfont->ascent;
		XftDrawStringUtf8(xftdraw, &xftclr[ColFg], xftfont,
		                  text_x, text_y, (XftChar8 *)buf, strlen(buf));

		snprintf(buf, sizeof(buf), "ESC to cancel  Click to execute");
		XftTextExtentsUtf8(dpy, xftfont, (XftChar8 *)buf, strlen(buf), &ext);
		text_x = (win_w - ext.xOff) / 2;
		text_y = win_h - 15;
		XftDrawStringUtf8(xftdraw, &xftclr[ColFg], xftfont,
		                  text_x, text_y, (XftChar8 *)buf, strlen(buf));
	}

	XFlush(dpy);
}

static int
action_at_pos(int mx, int my)
{
	int x, y, w, h;
	for (int i = 0; i < ActionLast; i++) {
		button_rect(i, &x, &y, &w, &h);
		if (mx >= x && mx < x + w && my >= y && my < y + h)
			return i;
	}
	return -1;
}

static void
start_countdown(int action)
{
	selected_action = action;
	countdown_remaining = countdown_sec_local;
	countdown_active = 1;
	draw();
}

static void
cancel_countdown(void)
{
	countdown_active = 0;
	hover_action = -1;
	draw();
}

static void
execute_action(int action)
{
	pid_t pid;

	XUnmapWindow(dpy, win);
	XFlush(dpy);

	pid = fork();
	if (pid == 0) {
		setsid();
		if (fork() == 0) {
			close(ConnectionNumber(dpy));
			execl("/bin/sh", "sh", "-c", cmds[action], (char *)NULL);
			_exit(1);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
	running = 0;
}

static void
handle(XEvent *ev)
{
	int a;
	KeySym ks;

	switch (ev->type) {
	case Expose:
		if (ev->xexpose.count == 0)
			draw();
		break;
	case ConfigureNotify:
		win_w = ev->xconfigure.width;
		win_h = ev->xconfigure.height;
		draw();
		break;
	case MotionNotify:
		a = action_at_pos(ev->xmotion.x, ev->xmotion.y);
		if (a != hover_action) {
			hover_action = a;
			draw();
		}
		break;
	case ButtonPress:
		a = action_at_pos(ev->xbutton.x, ev->xbutton.y);
		if (a < 0)
			break;
		if (a == ActionLock) {
			execute_action(a);
		} else if (countdown_active) {
			if (a == selected_action)
				execute_action(a);
			else
				start_countdown(a);
		} else {
			start_countdown(a);
		}
		break;
	case KeyPress:
		ks = XLookupKeysym(&ev->xkey, 0);
		if (ks == XK_Escape) {
			if (countdown_active)
				cancel_countdown();
			else
				running = 0;
		} else if (ks == XK_Tab || ks == XK_Down) {
			if (hover_action < 0)
				hover_action = 0;
			else
				hover_action = (hover_action + 1) % ActionLast;
			if (countdown_active) {
				selected_action = hover_action;
				countdown_remaining = countdown_sec_local;
			}
			draw();
		} else if (ks == XK_ISO_Left_Tab || ks == XK_Up) {
			if (hover_action < 0)
				hover_action = ActionLast - 1;
			else
				hover_action = (hover_action - 1 + ActionLast) % ActionLast;
			if (countdown_active) {
				selected_action = hover_action;
				countdown_remaining = countdown_sec_local;
			}
			draw();
		} else if (ks == XK_Return) {
			a = hover_action;
			if (a < 0)
				break;
			if (a == ActionLock) {
				execute_action(a);
			} else if (countdown_active) {
				if (a == selected_action)
					execute_action(a);
				else
					start_countdown(a);
			} else {
				start_countdown(a);
			}
		}
		break;
	case ClientMessage:
		if ((Atom)ev->xclient.data.l[0] == wm_delete_window)
			running = 0;
		break;
	}
}

static void
run(void)
{
	XEvent ev;

	while (running) {
		if (countdown_active && countdown_remaining > 0) {
			struct pollfd pfd = { ConnectionNumber(dpy), POLLIN };
			int ret = poll(&pfd, 1, 1000);
			if (ret == 0) {
				if (--countdown_remaining <= 0) {
					execute_action(selected_action);
					return;
				}
				draw();
			} else {
				while (XPending(dpy)) {
					XNextEvent(dpy, &ev);
					handle(&ev);
				}
			}
		} else {
			XNextEvent(dpy, &ev);
			handle(&ev);
		}
	}
}

int
main(int argc, char *argv[])
{
	if (argc == 2 && !strcmp(argv[1], "-v"))
		die("sysmenu-" VERSION);

	setup_x11();
	run();

	XftDrawDestroy(xftdraw);
	XftFontClose(dpy, xftfont);
	for (int i = 0; i < ColLast; i++)
		XftColorFree(dpy, DefaultVisual(dpy, screen),
		             DefaultColormap(dpy, screen), &xftclr[i]);
	XFreeGC(dpy, gc);
	XDestroyWindow(dpy, win);
	XCloseDisplay(dpy);

	return 0;
}
