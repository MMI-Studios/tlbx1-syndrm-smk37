/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AF_STORAGE_H
#define AF_STORAGE_H
#include <stdint.h>
#define AF_STORE_SLOTS 4u
#define AF_STORE_MAX 3840u
#define AF_STORE_PATCH_MAX 232u
#define AF_STORE_FIRST 0x9d000u
#define AF_STORE_END 0xa5000u
#define AF_STORE_MARKER 0xfe000u
enum {AF_STORE_OK=0,AF_STORE_UNOWNED=-1,AF_STORE_IO=-2,AF_STORE_INVALID=-3,AF_STORE_EMPTY=-4};
typedef struct {
 void *user;
 int (*read)(void*,uint32_t,void*,unsigned);
 int (*erase)(void*,uint32_t);
 int (*program)(void*,uint32_t,const void*,unsigned);
 uint32_t unit;
 unsigned mounted;
} af_storage;
#define AF_OWNER 0x314f4453u
#define AF_LEGACY_FIRST 0xf5000u
#define AF_LEGACY_MARKER 0xfd000u
#define AF_CLEAN_END 0xbd000u
#define AF_AUDIO_FIRST 0xc2000u
int af_storage_restore_pending(af_storage*);
int af_storage_begin_restore(af_storage*);
int af_storage_backup_read(af_storage*,unsigned,void*,unsigned);
int af_storage_validate_sector(unsigned,const uint8_t*);
int af_storage_switch(af_storage*,uint32_t,unsigned,uint8_t*);
int af_library_read(af_storage*,unsigned,unsigned,uint8_t*,uint32_t*);
int af_library_write(af_storage*,unsigned,const uint8_t*,unsigned);

int af_storage_range(uint32_t address,unsigned bytes);
int af_storage_mount(af_storage *store,uint32_t unit);
/* Explicit confirmed first Save may claim only a completely erased region. */
int af_storage_claim_erased(af_storage *store,uint32_t unit);
/* Explicit destructive provisioning only after owner's backup/confirmation.
 * Never called implicitly by mount/save/load or boot. */
int af_storage_initialize(af_storage *store,uint32_t unit);
unsigned af_storage_slots(af_storage *store);
int af_storage_save(af_storage *store,unsigned slot,const void *data,unsigned bytes);
int af_storage_load(af_storage *store,unsigned slot,void *data,unsigned capacity);
/* Device settings: append-only 16-byte records after the ownership header in the
 * marker sector (never touches patch slots). Only on a mounted (owned) store. */
#define AF_SETTING_POLYPHONY 1u
#define AF_SETTING_MIDI_CHANNEL 2u
#define AF_SETTING_MIDI_CLOCK 3u
#define AF_SETTING_MIDI_TRANSPORT 4u
#define AF_SETTING_RECORDS ((4096u-256u)/16u)
int af_storage_setting_load(af_storage *store,uint32_t key,uint32_t *value);
int af_storage_setting_save(af_storage *store,uint32_t key,uint32_t value);
int af_storage_patch_save(af_storage *store,unsigned slot,const void *data,unsigned bytes);
/* Restore one 4 KiB sector of a backup (same order as the backup: index 0..
 * AF_STORE_SLOTS*2-1 are the patch copies, AF_STORE_SLOTS*2 the marker). The
 * sector must be erased, a valid patch record of this layout for that slot, or
 * (marker) this firmware's ownership header. Headers are rewritten for `unit`, so a
 * backup can move to another keyboard. Erases, programs and verifies; the store is
 * left unmounted (mount it after the last sector). */
int af_storage_restore_sector(af_storage *store,unsigned index,uint8_t sector[4096],uint32_t unit);
int af_storage_patch_load(af_storage *store,unsigned slot,void *data,unsigned capacity);
unsigned af_storage_patch_slots(af_storage *store,unsigned bank);
#endif
