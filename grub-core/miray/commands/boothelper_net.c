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

#include "miray_cmd_boothelper_net.h"

#include <grub/dl.h>
#include <grub/command.h>
#include <grub/extcmd.h>

GRUB_MOD_LICENSE ("GPLv3+");

static grub_extcmd_t cmd_module_pxeinfo;
static grub_extcmd_t cmd_module2_pxeinfo;


GRUB_MOD_INIT(boothelper_net)
{
   cmd_module_pxeinfo = grub_register_extcmd ("miray_module_pxeinfo", miray_cmd_module_pxeinfo,
				     0, 0, N_("add multiboot module containing pxe boot information"), 0);

   cmd_module2_pxeinfo = grub_register_extcmd ("miray_module2_pxeinfo", miray_cmd_module2_pxeinfo,
				     0, 0, N_("add multiboot module containing pxe boot information"), 0);

}

GRUB_MOD_FINI(boothelper_net)
{
   grub_unregister_extcmd(cmd_module_pxeinfo);
   grub_unregister_extcmd(cmd_module2_pxeinfo);
}