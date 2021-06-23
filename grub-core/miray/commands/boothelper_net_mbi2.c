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
#include <grub/multiboot2.h>


grub_err_t
miray_cmd_module2_pxeinfo (grub_extcmd_context_t ctxt __attribute__ ((unused)),
                          int argc, char **args)
{
   grub_err_t err;
   grub_size_t buffersize = 6 * 1500;
   grub_size_t bufferused;
   grub_uint8_t * buffer;
   
   buffer = grub_malloc(buffersize);
   if (!buffer)
      return grub_errno;

   err = miray_machine_get_pxe_bootinfo(buffer, buffersize, &bufferused);
   if (err != GRUB_ERR_NONE)
   {
      grub_free(buffer);
      return err;
   }

   err = grub_multiboot2_add_module_buffer(buffer, bufferused, argc, args);
   grub_free(buffer);
   return err;
}
