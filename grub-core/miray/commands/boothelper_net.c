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
#include <grub/procfs.h>
#include <grub/mm.h>
#include <grub/safemath.h>
#include <grub/env.h>
#include <grub/random.h>
#include <grub/datetime.h>

GRUB_MOD_LICENSE ("GPLv3+");

#define NET_BOOTID_SIZE 16
static grub_uint8_t net_bootid[NET_BOOTID_SIZE];
static bool has_pxeinfo = false;

static char *
get_pxeinfo (grub_size_t *sz)
{
   grub_err_t err;
   grub_size_t buffersize = 6 * 1500;
   grub_size_t bufferused;
   grub_uint8_t * buffer;

   buffer = grub_malloc(buffersize);
   if (!buffer)
      return NULL;

   err = miray_machine_get_pxe_bootinfo(buffer, buffersize, &bufferused);
   if (err != GRUB_ERR_NONE)
   {
      grub_free(buffer);
      return NULL;
   }

   *sz = bufferused;
   return (char*)buffer;
}


// CPIO handling code based on loader/linux.c

struct newc_head
{
  char magic[6];
  char ino[8];
  char mode[8];
  char uid[8];
  char gid[8];
  char nlink[8];
  char mtime[8];
  char filesize[8];
  char devmajor[8];
  char devminor[8];
  char rdevmajor[8];
  char rdevminor[8];
  char namesize[8];
  char check[8];
} GRUB_PACKED;

static char
hex (grub_uint8_t val)
{
  if (val < 10)
    return '0' + val;
  return 'a' + val - 10;
}

static void
set_field (char *var, grub_uint32_t val)
{
  int i;
  char *ptr = var;
  for (i = 28; i >= 0; i -= 4)
    *ptr++ = hex((val >> i) & 0xf);
}

static grub_uint8_t *
make_header (grub_uint8_t *ptr,
             const char *name,
             grub_size_t len,
             grub_uint32_t ino,
             grub_uint32_t mode,
             grub_off_t fsize)
{
  struct newc_head *head = (struct newc_head *) ptr;
  grub_uint8_t *optr;
  grub_size_t oh = 0;
  grub_memcpy (head->magic, "070701", 6);
  set_field (head->ino, ino);
  set_field (head->mode, mode);
  set_field (head->uid, 0);
  set_field (head->gid, 0);
  set_field (head->nlink, 1);
  set_field (head->mtime, 0);
  set_field (head->filesize, fsize);
  set_field (head->devmajor, 0);
  set_field (head->devminor, 0);
  set_field (head->rdevmajor, 0);
  set_field (head->rdevminor, 0);
  set_field (head->namesize, len + 1);
  set_field (head->check, 0);
  optr = ptr;
  ptr += sizeof (struct newc_head);
  grub_memcpy (ptr, name, len);
  ptr += len;
  *ptr = '\0';
  ptr++;
  oh = ALIGN_UP_OVERHEAD (ptr - optr, 4);
  grub_memset (ptr, 0, oh);
  ptr += oh;
  return ptr;
}


static grub_err_t
get_newc_header_size(const char * path, grub_size_t * size)
{
   grub_size_t pos = 0;
   *size = 0;

   while (*path == '/')
      path++;

   while (path[pos])
   {
      while (path[pos] == '/')
         pos++;
      while (path[pos] && path[pos] != '/')
         pos++;

      if (grub_add(*size, ALIGN_UP(sizeof(struct newc_head) + pos + 1, 4), size))
      {
         grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
         return grub_errno;
      }
   }

   if (grub_add (*size, ALIGN_UP (sizeof (struct newc_head) + sizeof ("TRAILER!!!"), 4), size))
   {
      grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
      return grub_errno;
   }

   return GRUB_ERR_NONE;
}



static grub_uint8_t *
wrap_cpio(grub_size_t *sz, const char * path, const char * oldbuffer , grub_size_t oldsz)
{
   grub_uint8_t * buffer;
   grub_size_t namepos = 0;
   grub_size_t size;
   grub_size_t headersize = 0;
   grub_size_t bufferoff = 0;
   grub_uint32_t ino = 1;

   while (*path == '/')
      path++;

   if (get_newc_header_size(path, &headersize) != GRUB_ERR_NONE)
      return NULL;

   if (grub_add(oldsz, ALIGN_UP_OVERHEAD (oldsz, 4), &size))
      return NULL;

   if (grub_add(size, headersize, &size))
      return NULL;

   buffer = grub_malloc(size);
   if (!buffer)
      return NULL;

   while (1)
   {
      while (path[namepos] == '/')
         namepos++;
      while (path[namepos] && path[namepos] != '/')
         namepos++;
      if (!path[namepos])
         break;

      make_header (&buffer[bufferoff], path, namepos, ino, 040777, 0);
      ino++;
      if (grub_add(bufferoff, ALIGN_UP(sizeof(struct newc_head) + namepos + 1, 4), &bufferoff))
      {
         grub_free(buffer);
         grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
         return NULL;
      }
   }

   make_header (&buffer[bufferoff], path, grub_strlen (path), ino, 0100777, oldsz);
   ino++;
   if (grub_add(bufferoff, ALIGN_UP(sizeof(struct newc_head) + grub_strlen (path) + 1, 4), &bufferoff))
   {
      grub_free(buffer);
      grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
      return NULL;
   }

   grub_memcpy(&buffer[bufferoff], oldbuffer, oldsz);
   if (grub_add(bufferoff, oldsz, &bufferoff))
   {
      grub_free(buffer);
      grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
      return NULL;
   }

   grub_memset (&buffer[bufferoff], 0, ALIGN_UP_OVERHEAD (bufferoff, 4));
   if (grub_add(bufferoff, ALIGN_UP_OVERHEAD (bufferoff, 4), &bufferoff))
   {
      grub_free(buffer);
      grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
      return NULL;
   }

   make_header (&buffer[bufferoff], "TRAILER!!!", sizeof ("TRAILER!!!") - 1, 0, 0, 0);
   if (grub_add(bufferoff, ALIGN_UP(sizeof(struct newc_head) + sizeof ("TRAILER!!!"), 4), &bufferoff))
   {
      grub_free(buffer);
      grub_error (GRUB_ERR_OUT_OF_RANGE, "overflow detected");
      return NULL;
   }

   if (bufferoff != size)
   {
      grub_free(buffer);
      grub_error (GRUB_ERR_OUT_OF_RANGE, "initrd encode failed");
      return NULL;
   }

   *sz = size;
   return buffer;
}


static char *
get_pxeinfo_initrd (grub_size_t *sz)
{
   grub_uint8_t * buffer;
   grub_size_t tmpsz;
   char * tmp;

   tmp = get_pxeinfo(&tmpsz);
   if (!tmp)
      return NULL;

   buffer = wrap_cpio(sz, "/var/symobi/modules/pxeinfo.dat", tmp, tmpsz);
   grub_free(tmp);

   return (char*)buffer;
}


static char *
get_bootid (grub_size_t *sz)
{
   char * ret = grub_malloc(NET_BOOTID_SIZE);
   if (!ret)
      return NULL;

   grub_memcpy(ret, net_bootid, NET_BOOTID_SIZE);
   if (sz)
      *sz = NET_BOOTID_SIZE;
   return ret;
}

static char *
get_bootid_cpio (grub_size_t *sz)
{
   grub_uint8_t * buffer;
   grub_size_t tmpsz;
   char * tmp;

   tmp = get_bootid(&tmpsz);
   if (!tmp)
      return NULL;

   buffer = wrap_cpio(sz, "/var/symobi/modules/bootid.dat", tmp, tmpsz);
   grub_free(tmp);

   return (char*)buffer;
}


struct grub_procfs_entry entry_pxeinfo =
{
  .name = "pxeinfo",
  .get_contents = get_pxeinfo
};

struct grub_procfs_entry entry_pxeinfo_initrd =
{
  .name = "pxeinfo_initrd",
  .get_contents = get_pxeinfo_initrd
};


struct grub_procfs_entry entry_bootid =
{
  .name = "bootid",
  .get_contents = get_bootid
};

struct grub_procfs_entry entry_bootid_cpio =
{
  .name = "bootid_cpio",
  .get_contents = get_bootid_cpio
};

static int isZero(grub_uint8_t * buf, grub_size_t bufsize)
{
   for (grub_size_t i = 0; i < bufsize; i++)
      if (buf[i] != 0 )
         return 0;

   return 1;
}

static void addByte(grub_uint8_t * buf, grub_size_t bufsize, grub_uint8_t byte)
{
   grub_uint8_t tmp = buf[bufsize - 1];

   for (grub_size_t i = bufsize - 1; i > 0; i--)
      buf[i] = buf[i - 1];
   buf[0] = tmp;

   for (grub_size_t i = 0; i < (bufsize + 3) / 4; i++)
   {
      grub_uint8_t shift = i % 8;
      buf[i * 4] ^= ((byte << shift) | (byte >> (8 - shift)));
   }
}

static int createBootidVal(grub_uint8_t * buf, grub_size_t bufsize)
{
   if (miray_machine_get_random(buf, bufsize) == GRUB_ERR_NONE && !isZero(buf, bufsize))
      return 1;

   if (grub_crypto_get_random(buf, bufsize) == GRUB_ERR_NONE && !isZero(buf, bufsize))
      return 1;

   {
      struct grub_datetime now;
      grub_int64_t ts = 0;
      char * pxeinfo = NULL;
      grub_size_t pxesize = 0;


      grub_get_datetime(&now);
      grub_datetime2unixtime(&now, &ts);

      for (grub_size_t i = 0; i < sizeof(grub_uint64_t); i++)
         addByte(buf, bufsize, (grub_uint8_t)(ts << (i * 8)));

      const grub_uint8_t * ptr = (grub_uint8_t*)4096;

      for (int i = 0; i < 124 * 1024; i++)
      {
         if ((&ptr[i] < &buf[16]) && (&ptr[i + 24] > &buf[0]))
            continue;

         addByte(buf, bufsize, ptr[i]);
      }

      pxeinfo = get_pxeinfo(&pxesize);
      if (pxeinfo)
      {
         ptr = (grub_uint8_t*)pxeinfo;

         for (grub_size_t i = 0; i < pxesize; i++)
         addByte(buf, bufsize, ptr[i]);

         grub_free(pxeinfo);
      }

      return 1;
   }

   return 0;
}


GRUB_MOD_INIT(boothelper_net)
{
   grub_size_t tmpsize;
   char * tmp;

   grub_error_push();
   tmp = get_pxeinfo(&tmpsize);
   grub_error_pop();

   if (tmp)
   {
      grub_procfs_register ("pxeinfo", &entry_pxeinfo);
      grub_procfs_register ("pxeinfo_initrd", &entry_pxeinfo_initrd);
      has_pxeinfo = true;
      grub_free(tmp);
   }
   else
   {
      has_pxeinfo = false;
   }

   createBootidVal(net_bootid, NET_BOOTID_SIZE);

   grub_procfs_register ("bootid", &entry_bootid);
   grub_procfs_register ("bootid_cpio", &entry_bootid_cpio);

   char * e = grub_xasprintf("%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
                              net_bootid[0], net_bootid[1], net_bootid[2],net_bootid[3],
                              net_bootid[4], net_bootid[5], net_bootid[6],net_bootid[7],
                              net_bootid[8], net_bootid[9], net_bootid[10],net_bootid[11],
                              net_bootid[12], net_bootid[13], net_bootid[14],net_bootid[15]);
   grub_env_set("miray_bootid", e);
   grub_free(e);
}

GRUB_MOD_FINI(boothelper_net)
{
   if (has_pxeinfo)
   {
      grub_procfs_unregister (&entry_pxeinfo);
      grub_procfs_unregister (&entry_pxeinfo_initrd);
   }

   grub_procfs_unregister (&entry_bootid);
   grub_procfs_unregister (&entry_bootid_cpio);
}