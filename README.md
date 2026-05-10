sysmenu-1.0
===========
关机/重启/锁屏菜单，suckless 风格，X11 + Xft。
倒计时 5 秒后执行，中途可 ESC 取消或再次点击立即执行。锁屏无需倒计时。

依赖
----
- Xlib
- Xft (libxft)
- fontconfig

构建
----
	make
	sudo make install

用法
----
	sysmenu        # 打开菜单
	sysmenu -v     # 查看版本

操作
----
- 鼠标悬停：按钮高亮
- 点击 Shutdown / Restart：进入 5 秒倒计时
- 倒计时中再次点击：立即执行
- 倒计时中点击其他按钮：切换操作
- ESC：取消倒计时（再次 ESC 退出程序）
- 点击 Lock：立即锁屏
- 关闭窗口：退出

Xresources
----------
所有外观选项可通过 ~/.Xresources 或 ~/.Xdefaults 配置：

	! 字体（Xft 字体描述串）
	sysmenu.font: JetBrainsMono Nerd Font Propo:style=Bold:size=10

	! 颜色（十六进制）
	sysmenu.background:        #222222
	sysmenu.foreground:        #cccccc
	sysmenu.backgroundSelected: #005577
	sysmenu.foregroundSelected: #ffffff
	sysmenu.backgroundHover:   #333333

	! 倒计时秒数
	sysmenu.countdown: 5

修改后执行 xrdb -merge ~/.Xresources 加载配置，再启动 sysmenu 即可生效。

dwm 集成
--------
在 dwm 的 config.def.h 中添加：

	static const char *sysmenucmd[] = { "sysmenu", NULL };

	// keys[] 数组中：
	{ MODKEY, XK_s, spawn, {.v = sysmenucmd } },

然后 rm config.h && make clean install。
