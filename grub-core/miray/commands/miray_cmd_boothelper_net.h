/*
 *  Extension for GRUB  --  GRand Unified Bootloader
 *  Copyright (C) 2010-2021 Miray Software <oss@miray.de>
 *
 *  GRUB is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  GRUB is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with GRUB.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MIRAY_CMD_BOOTHELPER_NET_C
#define MIRAY_CMD_BOOTHELPER_NET_C

#include <grub/command.h>
#include <grub/extcmd.h>
#include <grub/err.h>
#include <grub/types.h>

grub_err_t
miray_machine_get_pxe_bootinfo(grub_uint8_t * buffer, grub_size_t buffersize, grub_size_t * bufferused);

grub_err_t
miray_cmd_module_pxeinfo (grub_extcmd_context_t ctxt, int argc, char **args);

grub_err_t
miray_cmd_module2_pxeinfo (grub_extcmd_context_t ctxt, int argc, char **args);

#endif