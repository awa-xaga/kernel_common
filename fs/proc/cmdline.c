// SPDX-License-Identifier: GPL-2.0
/*
 * Ported from the sdm845 4.19 kernel:
 *   ceea13e5a193 ("fs: proc: Add PROC_CMDLINE_APPEND_ANDROID_FORCE_NORMAL_BOOT")
 *   Author: Yumi Yukimura <me.cafebabe@gmail.com>
 *   Co-authored-by: jabashque <jabashque@gmail.com>
 */
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/string.h>
#include <asm/setup.h>

#ifdef CONFIG_PROC_CMDLINE_APPEND_ANDROID_FORCE_NORMAL_BOOT
#define ANDROID_FORCE_NORMAL_BOOT_STR	" androidboot.force_normal_boot=1"
#endif

static char proc_command_line[COMMAND_LINE_SIZE];

static void __init proc_command_line_init(void)
{
	const char *suffix = "";

#ifdef CONFIG_PROC_CMDLINE_APPEND_ANDROID_FORCE_NORMAL_BOOT
	if (strstr(saved_command_line, "skip_initramfs"))
		suffix = ANDROID_FORCE_NORMAL_BOOT_STR;
#endif

	scnprintf(proc_command_line, sizeof(proc_command_line), "%s%s",
		  saved_command_line, suffix);
}

static int cmdline_proc_show(struct seq_file *m, void *v)
{
	seq_puts(m, proc_command_line);
	seq_putc(m, '\n');
	return 0;
}

static int __init proc_cmdline_init(void)
{
	proc_command_line_init();

	proc_create_single("cmdline", 0, NULL, cmdline_proc_show);
	return 0;
}
fs_initcall(proc_cmdline_init);
