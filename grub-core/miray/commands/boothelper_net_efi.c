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

#include <grub/efi/api.h>
#include <grub/efi/efi.h>
#include <grub/mm.h>
#include <grub/err.h>

static grub_efi_guid_t rng_guid = GRUB_EFI_RNG_PROTOCOL_GUID;

grub_err_t
miray_machine_get_pxe_bootinfo(grub_uint8_t * buffer, grub_size_t buffersize, grub_size_t * bufferused)
{
   grub_efi_loaded_image_t *image = NULL;

   if (!grub_efi_net_config)
      return grub_error(GRUB_ERR_NET_NO_CARD, "No network configuration");

   image = grub_efi_get_loaded_image (grub_efi_image_handle);
   if (image == NULL)
   {
      grub_dprintf("miray", "No Image\n");
      return grub_error(GRUB_ERR_UNKNOWN_DEVICE, "coudl not get loaded image");
   }

   return miray_efinet_pxe_get_buffer (image->device_handle, buffer, buffersize, bufferused);
}

grub_err_t
miray_machine_get_random(grub_uint8_t * buffer, grub_size_t buffersize)
{
   grub_efi_rng_protocol_t * rng;

   rng = grub_efi_locate_protocol (&rng_guid, NULL);

   if (rng)
   {
      grub_efi_status_t status = efi_call_4 (rng->get_rng, rng, NULL, buffersize, buffer);
      if (status == GRUB_EFI_SUCCESS)
         return GRUB_ERR_NONE;
   }

   return GRUB_ERR_TEST_FAILURE;
}
