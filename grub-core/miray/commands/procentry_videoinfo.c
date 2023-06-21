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

#include <grub/dl.h>
#include <grub/procfs.h>
#include <grub/mm.h>
#include <grub/video.h>
#include <grub/safemath.h>

GRUB_MOD_LICENSE ("GPLv3+");

struct hook_ctx
{
   char * buffer;
   grub_size_t buffersize;
   grub_size_t bufferused;
};

static int
hook (const struct grub_video_mode_info *info, void *hook_arg)
{
   struct hook_ctx *ctx = hook_arg;
   grub_size_t bufferremain;
   int ret;

   if (grub_sub(ctx->buffersize, ctx->bufferused, &bufferremain))
      return 1;

   if (info->mode_type & GRUB_VIDEO_MODE_TYPE_RGB)
   {                                                                 /* md, tp,w   h   bpp pch red     green   blue    reserved  */
      ret = grub_snprintf(&ctx->buffer[ctx->bufferused], bufferremain, "%d, 1, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d\n",
                           info->mode_number, info->width, info->height, info->bpp, info->pitch,
                           info->red_field_pos, info->red_mask_size,
                           info->green_field_pos, info->green_mask_size,
                           info->blue_field_pos, info->blue_mask_size,
                           info->reserved_field_pos, info->reserved_mask_size);
   }
   else
   {
      int type = 0;
      if (info->mode_type & GRUB_VIDEO_MODE_TYPE_INDEX_COLOR)
         type = 2;

      ret = grub_snprintf(&ctx->buffer[ctx->bufferused], bufferremain, "%d, %d, %d, %d, %d, %d, 0, 0, 0, 0, 0, 0, 0, 0\n",
                           info->mode_number, type, info->width, info->height, info->bpp, info->pitch);
   }
   if (ret < 0 || (grub_size_t)ret >= bufferremain)
      return 1;

   ctx->bufferused += ret;
   return 0;
}

static char *
get_videoinfo (grub_size_t *sz)
{
   struct hook_ctx ctx;

   ctx.buffersize = 4 * 1024;
   ctx.bufferused = 0;

   if (!grub_video_adapter_active)
      return NULL;

   if (!grub_video_adapter_active->iterate)
      return NULL;

   ctx.buffer = grub_malloc(ctx.buffersize);
   if (!ctx.buffer)
      return NULL;

   {
      grub_size_t bufferremain;
      int ret;

      if (grub_sub(ctx.buffersize, ctx.bufferused, &bufferremain))
      {
         grub_free(ctx.buffer);
         grub_error(GRUB_ERR_BAD_ARGUMENT, "remain adjust failed for header");
         return NULL;
      }

      ret = grub_snprintf(&ctx.buffer[ctx.bufferused], bufferremain, "mode, type, width, height, bpp, pitch, "
                                                                 "rpos, rsize, "
                                                                 "gpos, gsize, "
                                                                 "bpos, bsize, "
                                                                 "apos, asize\n");
      if (ret < 0 || (grub_size_t)ret >= bufferremain)
      {
         grub_free(ctx.buffer);
         grub_error(GRUB_ERR_BAD_ARGUMENT, "buffer too small for header");
         return NULL;
      }

      ctx.bufferused += ret;
   }

   if (grub_video_adapter_active->iterate(hook, &ctx))
   {
      grub_free(ctx.buffer);
      grub_error(GRUB_ERR_BAD_ARGUMENT, "iterate failed");
      return NULL;
   }

   *sz = ctx.bufferused;
   return ctx.buffer;
}

struct grub_procfs_entry entry_videoinfo =
{
  .name = "videoinfo",
  .get_contents = get_videoinfo
};

GRUB_MOD_INIT(procvideoinfo)
{
   grub_procfs_register ("videoinfo", &entry_videoinfo);
}

GRUB_MOD_FINI(procvideoinfo)
{
   grub_procfs_unregister (&entry_videoinfo);
}
