// [DR-1.0.1 #27] [DR-1.0.1 #128] [DR-1.0.1 #129] [DR-1.0.1 #148] Public header of module persist:
// the original-format and own-format save codecs, the load choice (TA-1.0.1 §3, §4.8). #128 adds
// TA-1.0.1.5 §4.3, the original codec's files: the last-save record DEFAULT.NAM, the .SFI built
// from and split back into the current game's state files, and a save's three files read and
// checked whole (coding plan CP_128 D-1; [DR-1.0.1 #184] the read is now the one file's). #129
// adds §4.4, the all-or-nothing writer (coding plan CP_129 D-1). #148 adds TA-1.0.1.6 §4.4's
// persist_nam_path, the save a last-save record names (coding plan CP_148 D-5). [DR-1.0.1 #183]
// adds TA-1.0.1.7 §4.3's save file: its CRC-32, its build from the three sections and its reader's
// check (coding plan CP_183 D-1 to D-7). [DR-1.0.1 #184] adds the pack and the one file's read,
// persist_original_read goes (CP_184 D-6, D-7). [DR-1.0.1 #339] persist_sfi_split's snapshot
// parameter (TA-1.0.1.11 AD-6; CP_339 D-1). Port-only functions, without state; main thread only.
#ifndef SJ_PERSIST_PERSIST_H
#define SJ_PERSIST_PERSIST_H

#include <stdbool.h>
#include <stdint.h>

#include "game/world/world.h"

// [DR-1.0.1 #128] TA-1.0.1.5 §4.3.
enum { PERSIST_NAM_SIZE = 60 };

// [DR-1.0.1 #128] DEFAULT.NAM's 60 bytes (GD-1.0.1 PD-13): name's bytes before its NUL, at most
// 60, then zeros, so no byte of a buffer's stale text past the NUL reaches the record.
void persist_nam_encode(const char *name, uint8_t out[PERSIST_NAM_SIZE]);

// [DR-1.0.1 #128] The .SFI built from the current game's state files, in the original's order and
// with its error exits (80h, 0AAh, 0B8h, 0C7h, 0DAh): DEFAULT.CRW, OPCREW.CRW (a count word of 0
// when temp or when the file cannot be opened), DEFAULT.CRG, DEFAULT.PIM, CREW.PIM for
// sailor_count, the six PORT<n>.ROL (names formed in g_sprintf_buf), CAPLOG.LOG's uint32_t length
// and bytes. One count word and one 550-byte record buffer serve the whole build, zero at its start
// (TA-1.0.1.5 AD-7). Returns malloc's bytes, which the caller frees, with *size their count; NULL
// with *size 0 when no memory is had.
uint8_t *persist_sfi_build(bool temp, int16_t sailor_count, uint32_t *size);

// [DR-1.0.1 #128] The .SFI's parts as the read found them ([DR-1.0.1 #184] persist_save_read, which
// replaces the three-file read: TA-1.0.1.7 §4.3). A part's offset is its first byte (the count
// word of crew, opcrew and cargo; the length word of caplog), so each part runs to the next one's
// offset; caplog_size is the bytes after the length word that the split writes to CAPLOG.LOG.
typedef struct PersistSfiParts {
    int16_t crew_count, opcrew_count, cargo_count, sailor_count;
    uint32_t crew, opcrew, cargo, party_items, crew_items, ports, caplog; /* the parts' offsets */
    uint32_t caplog_size;                                                 /* CAPLOG.LOG's bytes */
} PersistSfiParts;

// [DR-1.0.1 #128] A save read whole: world is the caller's World with the five parts read (what
// the format does not hold stays the caller's); sfi is malloc's, sfi_size bytes. [DR-1.0.1 #184]
// persist_save_read fills it, world.owners from the file's OWNR, [DR-1.0.1 #173] and the enemy
// crew table's entries 120-143 from ECHP.
typedef struct PersistLoad {
    World world;
    PARTY party;
    uint8_t *sfi;
    uint32_t sfi_size;
    PersistSfiParts parts;
} PersistLoad;

// [DR-1.0.1 #128] Writes the current game's state files from a load that [DR-1.0.1 #184]
// persist_save_read filled, in the original's order, each whole (TA-1.0.1.5 AD-4): OPCREW.CRW only
// when its count is not 0, CAPLOG.LOG caplog_size bytes; a failed create is the original's error
// exit (187h, 19Ch, 1AAh, 1BEh, 1CDh, 1E4h, 1F1h), a failed write is ignored. The .ROL names are
// formed in g_sprintf_buf. [DR-1.0.1 #339] TA-1.0.1.11 AD-6 (§4.3; CP_339 D-1): with snapshot
// true (load_game on C11's snapshot), DEFAULT.CRW, DEFAULT.PIM and CREW.PIM are not written and
// keep their bytes; the other files are written as for a save, OPCREW.CRW by its count as above.
void persist_sfi_split(const PersistLoad *load, bool snapshot);

// [DR-1.0.1 #128] Frees load->sfi and sets it NULL and sfi_size 0, so a second call, or a call on
// a failed load, does nothing.
void persist_load_free(PersistLoad *load);

// [DR-1.0.1 #129] TA-1.0.1.5 §4.4: a save's files, written all or nothing (GD-1.0.1 PD-25; AD-5).
enum { PERSIST_NAME_SIZE = 96, PERSIST_FILES_MAX = 5 };
typedef struct PersistFile {
    char name[PERSIST_NAME_SIZE];
    uint8_t *bytes; /* malloc's, the list's until persist_save_free */
    uint32_t size;
} PersistFile;
typedef struct PersistSave {
    PersistFile files[PERSIST_FILES_MAX];
    int16_t count;
} PersistSave;

// [DR-1.0.1 #148] TA-1.0.1.6 §4.4 (GD-1.0.1 PD-9, PD-66): the .GSF path of the save a last-save
// record names. False, out untouched, when the record holds no NUL in its PERSIST_NAM_SIZE bytes.
// Else the name before the NUL, with C:\SPELLJAM\ put before it when it holds neither a drive (a
// letter and ':' first) nor a '\', is kept when files_resolve of it with ".gsf" appended gives
// FILES_SAVE: out is that name with ".gsf", its letter case the record's; true. At most 75
// characters, so out fits PERSIST_NAME_SIZE. [DR-1.0.1 #182] Otherwise (a name outside the save
// folder) false, out untouched (TA-1.0.1.7 §4.4, GD-1.0.1 PD-9).
bool persist_nam_path(const uint8_t record[PERSIST_NAM_SIZE], char out[PERSIST_NAME_SIZE]);

// [DR-1.0.1 #129] Appends a file: name copied, bytes (malloc's) taken with their size. False with
// bytes freed for a NULL save or name, a name of PERSIST_NAME_SIZE characters or more, and a count
// outside 0 to PERSIST_FILES_MAX - 1 (the list full); false for NULL bytes, the list unchanged.
bool persist_add(PersistSave *save, const char *name, uint8_t *bytes, uint32_t size);

// [DR-1.0.1 #129] Writes every file of the list, or none (TA-1.0.1.5 §4.4): true when all are
// written, true for an empty list; false before any call for NULL and for a count outside 0 to
// PERSIST_FILES_MAX. Each name resolves first: one that does not, or in FILES_ROOT, fails the save
// before any write; one in the current game or the installation is proc_fatal(FATAL_PORT, 0,
// "persist_write_all <NAME>"), <NAME> its place (FilesPlace.rel); the first file of the list that
// fails decides. Hand-off entries are written without backups. A save-folder file's backup is
// C:\SPELLJAM\<rel> with the extension replaced by '!' and its first two characters (S1.GSF:
// S1.!GS). Three steps, none of which waits: (1) each existing save-folder file renamed to its
// backup, a leftover there removed first; (2) each file written whole, by one open 'w' and writes
// of at most FFFFh bytes; a failure's undo removes the files step 2 created, then puts each
// set-aside file back by a rename onto a free name or by its backup's bytes written over its name;
// (3) each existing backup removed. A failed call of an undo or of step 3 is logged.
// [DR-1.0.1 #184] A save's one file NAME.GSF is held as NAME_save.sav and its backup NAME.!GS as
// NAME_save.bak (engine/files' stored names, TA-1.0.1.7 §4.2).
bool persist_write_all(const PersistSave *save);

// [DR-1.0.1 #129] Frees each file's bytes, setting them NULL and the size 0, and sets count 0; a
// second call does nothing.
void persist_save_free(PersistSave *save);

// [DR-1.0.1 #183] TA-1.0.1.7 §4.3, AD-5 on TA-1.0.1 §4.8's frame: the save's one file. Version 1,
// little-endian: "SJPS", format_version (uint16), section_count [DR-1.0.1 #173] 5 (uint16), five
// table entries {tag[4], offset uint32, length uint32} for ".GSF", ".PTY", ".SFI", "OWNR" and
// "ECHP", offsets counted from the file's first byte (CP_183 D-1); the sections in that order, the
// first at offset 68, each next right after the one before; then the CRC-32 of every byte before
// it. OWNR is WorldOwners as PERSIST_OWNR_SIZE bytes: port[0..5], then building[0][0..9] to
// building[5][0..9], each a uint16. ECHP is the enemy crew table's entries
// WORLD_GSF_ENEMY_CREW_HP to WORLD_ENEMY_CREW_HP_SLOTS - 1 (120-143) as PERSIST_ECHP_SIZE bytes,
// each an int16 (GD:PD-69; TA-1.0.1.5 §4.2).
enum { PERSIST_FORMAT_VERSION = 1, PERSIST_OWNR_SIZE = 132, PERSIST_ECHP_SIZE = 48 };

// [DR-1.0.1 #183] The three sections that hold the original codec's bytes: the .GSF, the .PTY and
// the .SFI, each a span of size bytes.
typedef struct PersistSections {
    const uint8_t *gsf, *pty, *sfi;
    uint32_t gsf_size, pty_size, sfi_size;
} PersistSections;

// [DR-1.0.1 #183] TA-1.0.1 §4.8's CRC-32 of size bytes: reflected polynomial EDB88320h, start and
// final XOR FFFFFFFFh ("123456789" gives CBF43926h); 0 for size 0, which reads nothing.
uint32_t persist_crc32(const uint8_t *bytes, uint32_t size);

// [DR-1.0.1 #183] The file's bytes from malloc, which the caller frees, with *size their count:
// the header, the table, the three spans copied whole as they are, OWNR from *owners, [DR-1.0.1
// #173] ECHP from enemy_crew_hp's entries 120-143 (a table of WORLD_ENEMY_CREW_HP_SLOTS entries,
// the World's or the caller's own; entries 0-119 never read), the CRC. NULL with *size 0 when a
// span fails its check (the .GSF at least WORLD_GSF_SIZE bytes, the .PTY at least PARTY_SIZE, the
// .SFI's parts inside it with the .PTY's sailor_count: C5's checks), when the file would pass
// UINT32_MAX bytes, or when memory runs out. *in, its spans, *owners and enemy_crew_hp are only
// read; the .GSF span is not read before the check passes.
uint8_t *persist_file_build(const PersistSections *in, const WorldOwners *owners,
                            const int16_t *enemy_crew_hp, uint32_t *size);

// [DR-1.0.1 #183] The reader's check of size bytes at file. False, *out, *owners and [DR-1.0.1
// #173] enemy_crew_hp untouched, when the file is unreadable (TA-1.0.1.7 §4.3): shorter than its
// header, table and CRC; another magic; a format_version of 0 or above PERSIST_FORMAT_VERSION; a
// section_count other than 5; a CRC that is not the CRC of the bytes before it; a table other than
// the five tags in their order; a section off its place in the layout; a span failing
// persist_file_build's checks; an OWNR of other than PERSIST_OWNR_SIZE bytes; an ECHP of other
// than PERSIST_ECHP_SIZE bytes. No byte at or past file + size is read. True: out's spans point
// into file, *owners is OWNR decoded, enemy_crew_hp's entries 120-143 take ECHP's values and its
// entries 0-119 stay as they were (a table of WORLD_ENEMY_CREW_HP_SLOTS entries).
bool persist_file_sections(const uint8_t *file, uint32_t size, PersistSections *out,
                           WorldOwners *owners, int16_t *enemy_crew_hp);

// [DR-1.0.1 #184] TA-1.0.1.7 §4.3 (coding plan CP_184 D-6): the list's last three files, a save's
// .GSF, .PTY and .SFI in that order, become the one file persist_file_build makes from their bytes,
// world->owners and [DR-1.0.1 #173] world->enemy_crew_hp: it takes the first's slot and name, the
// three blocks are freed, the two other slots are cleared (bytes NULL, size 0, name "") and count
// drops by 2. False, the list as it was, for NULL save or world, a count below 3 or above
// PERSIST_FILES_MAX, or a failed build.
bool persist_save_pack(PersistSave *save, const World *world);

// [DR-1.0.1 #184] TA-1.0.1.7 §4.3 (coding plan CP_184 D-7): the save file name read whole through
// the file layer ('r', reads of at most FFFFh bytes) and checked by persist_file_sections. True
// with *out filled: out->world is *current with the .GSF's five parts (and the enemy crew table's
// entries 0-119) decoded over it, owners from OWNR, [DR-1.0.1 #173] the table's entries 120-143
// from ECHP, out->party the .PTY's, out->sfi a malloc'ed copy of the .SFI and out->parts its parts.
// False, *out all zero bytes (sfi NULL), for NULL name or current, a name that cannot be opened, an
// unreadable file, or no memory. No state outside *out changes; current must not point into *out.
bool persist_save_read(const char *name, const World *current, PersistLoad *out);

#endif
