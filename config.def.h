/* See LICENSE file for copyright and license details. */

/* appearance */
static const char *font = "JetBrainsMono Nerd Font Propo:style=Bold:size=10";
static const char *colors[ColLast] = {
	"#222222",   /* background */
	"#cccccc",   /* foreground */
	"#005577",   /* selected background */
	"#ffffff",   /* selected foreground */
	"#333333",   /* hover background */
};
static const unsigned int countdown_sec = 5;

/* layout */
#define WIN_W 280
#define WIN_H 300

/* actions */
static const char *labels[ActionLast] = {
	"Shutdown",
	"Restart",
	"Lock",
};
static const char *cmds[ActionLast] = {
	"systemctl poweroff",
	"systemctl reboot",
	"slock",
};
static const char *countdown_msgs[ActionLast] = {
	"Shutting down",
	"Restarting",
	"Locking",
};
