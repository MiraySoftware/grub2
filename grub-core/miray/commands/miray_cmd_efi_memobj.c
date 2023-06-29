/*
 *  Extension for GRUB  --  GRand Unified Bootloader
 *  Copyright (C) 2023 Miray Software <oss@miray.de>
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
#include <grub/command.h>
#include <grub/file.h>
#include <grub/efi/api.h>
#include <grub/efi/efi.h>
#include <grub/efi/memory.h>
#include <grub/env.h>

GRUB_MOD_LICENSE ("GPLv3+");

#define MEMDIR_EFI_DIR_TYPE GRUB_EFI_LOADER_DATA
#define MEMDIR_EFI_ENTRY_TYPE GRUB_EFI_LOADER_DATA

// Unfortunately these values do not work on the GA-Z97X-SLI mainboard
//#define MEMDIR_EFI_DIR_TYPE 0x800000ff
//#define MEMDIR_EFI_ENTRY_TYPE 0x800000fe

// {093A37DA-1A4A-46DD-88D7-CC224579B30E}
#define MEMDIR_TYPE_GUID \
   { 0x93a37da, 0x1a4a, 0x46dd, { 0x88, 0xd7, 0xcc, 0x22, 0x45, 0x79, 0xb3, 0xe } }
#define MEMDIR_MAX_ENTRY_COUNT 63

#define MEMDIR_MAX_NAME_LENGTH 52

//#define USE_EFI_ALLOC

#ifdef USE_EFI_ALLOC
static void * memobj_alloc(grub_size_t size, grub_efi_uintn_t pagetype)
{
   grub_efi_status_t status;
   grub_efi_physical_address_t paddr = 0;
   grub_efi_uintn_t pages = GRUB_EFI_BYTES_TO_PAGES(size);

   status = efi_call_4 (grub_efi_system_table->boot_services->allocate_pages,
                        GRUB_EFI_ALLOCATE_ANY_PAGES, pagetype, 1, &paddr);
   if (status != GRUB_EFI_SUCCESS)
   {
      grub_error(GRUB_ERR_OUT_OF_MEMORY, "No memory to allocate");
      return NULL;
      
   }

   return (void *)paddr;
}

static void memobj_free(void * ptr)
{
   grub_efi_status_t status;
   grub_efi_physical_address_t paddr = (grub_efi_physical_address_t)ptr;

   if (!ptr)
      return;

   status = efi_call_2 (grub_efi_system_table->boot_services->free_pages, paddr, 1);
   if (status != GRUB_EFI_SUCCESS)
      grub_error(GRUB_ERR_BAD_ARGUMENT, "Failed to free memory");
}

#else

static void * memobj_alloc(grub_size_t size, grub_efi_uintn_t pagetype __attribute__ ((unused)))
{
   size = ALIGN_UP(size, GRUB_EFI_PAGE_SIZE);
   
   return grub_memalign(GRUB_EFI_PAGE_SIZE, size);
}

static void memobj_free(void * ptr)
{
   grub_free(ptr);
}
#endif

struct MemDirHeader
{
   grub_guid_t    typeGuid;
   grub_uint32_t  entryCount;
   grub_uint8_t   __reserved[44];
} GRUB_PACKED;

struct MemDirEntry
{
   grub_uint64_t startaddr;
   grub_uint32_t size;
   char          name[MEMDIR_MAX_NAME_LENGTH];
} GRUB_PACKED;

struct MemDir
{
   struct MemDirHeader header;
   struct MemDirEntry  entries[MEMDIR_MAX_ENTRY_COUNT];
} GRUB_PACKED;


static struct MemDir * memdir = NULL;

static grub_err_t
miray_memfile_init_header(void)
{
   grub_guid_t typeGuid = MEMDIR_TYPE_GUID;
   char * envstr;

   if (memdir != NULL)
      return GRUB_ERR_NONE;

   memdir = memobj_alloc(GRUB_EFI_PAGE_SIZE, MEMDIR_EFI_DIR_TYPE);
   if (!memdir)
      return grub_errno;

   grub_memset(memdir, 0, sizeof(struct MemDir));

   memdir->header.typeGuid = typeGuid;
   memdir->header.entryCount = 0;

   envstr = grub_xasprintf ("0x%08" PRIxGRUB_UINT64_T, (grub_uint64_t) ((grub_addr_t)memdir));
   if (envstr)
   {
      grub_env_set ("miray_memobj_dir", envstr);
      grub_free(envstr);
   }
   
   grub_env_export ("miray_memobj_dir");

   return GRUB_ERR_NONE;
}

static grub_err_t
miray_memobj_free_header(void)
{
   if (!memdir)
      return GRUB_ERR_NONE;
   
   if (memdir->header.entryCount > 0)
      return grub_error(GRUB_ERR_BAD_ARGUMENT, "List not empty");

   memobj_free(memdir);

   grub_env_unset("miray_memobj_dir");

   memdir = NULL;
   return GRUB_ERR_NONE;
}

static grub_err_t
miray_memobj_clear_entries(void)
{
   if (!memdir)
      return GRUB_ERR_NONE;

   for (grub_uint32_t i = 0; i < memdir->header.entryCount; i++)
   {
      memobj_free((void*)((grub_addr_t)memdir->entries[i].startaddr));
   }

   memdir->header.entryCount = 0;
   return GRUB_ERR_NONE;
}


static grub_err_t
miray_memobj_add(grub_command_t cmd __attribute__ ((unused)), int argc, char **args)
{
   grub_file_t file = 0;
   grub_ssize_t size;
   grub_size_t storenamelength = 0;
   void * buffer;

   if (!memdir)
      return grub_error(GRUB_ERR_OUT_OF_MEMORY, "dir not initialized");

   if (argc < 2)
      return grub_error (GRUB_ERR_BAD_ARGUMENT, "Filename and storename expected");

   storenamelength = grub_strlen(args[1]);
   if (storenamelength == 0 || storenamelength + 1 >= MEMDIR_MAX_NAME_LENGTH)
      return grub_error (GRUB_ERR_BAD_ARGUMENT, "Storename too long");

   file = grub_file_open (args[0], GRUB_FILE_TYPE_MIRAY_MODULE | GRUB_FILE_TYPE_NO_DECOMPRESS);
   if (! file)
      return grub_errno;

   size = grub_file_size (file);
   if (!size)
   {
      grub_file_close(file);
      return grub_error (GRUB_ERR_BAD_ARGUMENT, "Empty file");
   }

   if (memdir->header.entryCount >= MEMDIR_MAX_ENTRY_COUNT)
   {
      grub_file_close(file);
      return grub_error(GRUB_ERR_OUT_OF_MEMORY, "TOO MANY ENTRIES");
   }

   buffer = memobj_alloc(size, MEMDIR_EFI_ENTRY_TYPE);
   if (!buffer)
      return grub_errno;

   if (grub_file_read (file, buffer, size) != size)
   {
      grub_file_close(file);
      memobj_free(buffer);
      if (!grub_errno)
         grub_error(GRUB_ERR_FILE_READ_ERROR, "Could not read full file");
      return grub_errno;
   }

   memdir->entries[memdir->header.entryCount].startaddr = (grub_uint64_t) ((grub_addr_t)buffer);
   memdir->entries[memdir->header.entryCount].size = size;
   grub_memcpy(&memdir->entries[memdir->header.entryCount].name[0], args[1], storenamelength);  
   if (storenamelength < MEMDIR_MAX_NAME_LENGTH)
      grub_memset(&memdir->entries[memdir->header.entryCount].name[storenamelength], 0, MEMDIR_MAX_NAME_LENGTH - storenamelength);
   
   memdir->header.entryCount++;
   
   return GRUB_ERR_NONE;
}

static grub_err_t
miray_memobj_clear(grub_command_t cmd __attribute__ ((unused)), int argc __attribute__ ((unused)), char **args __attribute__ ((unused)))
{
   return miray_memobj_clear_entries();
}

static grub_command_t cmd_add, cmd_clear;


GRUB_MOD_INIT(efi_memobj)
{
   memdir = NULL;

   if (miray_memfile_init_header() != GRUB_ERR_NONE)
      return;

   COMPILE_TIME_ASSERT(sizeof(struct MemDirHeader) == 64)
   COMPILE_TIME_ASSERT(sizeof(struct MemDirEntry) == 64)
   COMPILE_TIME_ASSERT(sizeof(struct MemDir) == GRUB_EFI_PAGE_SIZE)

   cmd_add = grub_register_command("miray_memobj_add", miray_memobj_add, 0, N_("Add file as memory area"));

   cmd_clear = grub_register_command("miray_memobj_clear", miray_memobj_clear, 0, N_("Clear memory areas"));
}

GRUB_MOD_FINI(efi_memobj)
{
   if (!memdir)
      return;
   
   grub_unregister_command(cmd_add);
   grub_unregister_command(cmd_clear);

   miray_memobj_clear_entries();
   miray_memobj_free_header();
}
