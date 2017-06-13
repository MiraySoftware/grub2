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

#include <grub/i386/pc/kernel.h>
#include <grub/i386/pc/boot.h>
#include <grub/i386/pc/pxe.h>
#include <grub/err.h>

static inline grub_uint8_t grub_boot_drive(void)
{
   return grub_boot_device >> 24;
}

grub_err_t
miray_machine_get_pxe_bootinfo(grub_uint8_t * buffer, grub_size_t buffersize, grub_size_t * bufferused)
{

   if (grub_boot_drive() != GRUB_BOOT_MACHINE_PXE_DL || !grub_pc_net_config)
      return grub_error(GRUB_ERR_NET_NO_CARD, "No net config");

   return miray_pc_pxe_get_buffer (buffer, buffersize, bufferused);
}

grub_err_t
miray_machine_get_random(grub_uint8_t * buffer __attribute__ ((unused)), grub_size_t buffersize __attribute__ ((unused)))
{
   return GRUB_ERR_TEST_FAILURE;
}