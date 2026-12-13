// [DR-1.0.1 #27] [DR-1.0.1 #56] [DR-1.0.1 #57] Public header of module engine/files: the game file
// namespace (TA-1.0.1 §3, §4.3). #56 gives TA-1.0.1.2 §4.4.1, the namespace's resolution (coding
// plan CP_56 D-1, D-8 to D-12); #57 gives §4.4.2-§4.4.5: the stores' objects, the file layer (row
// F3), the DOS calls (row F1), the hand-off store and files_reset (coding plan CP_57 D-1 to D-11).
// [DR-1.0.1 #184] TA-1.0.1.7 §4.2's saves' names. [DR-1.0.1 #186] TA-1.0.1.7 §4.2's directory
// calls (row F2; coding plan CP_186 D-1 to D-10). Main thread only (TA-1.0.1.2 §7).
#ifndef SJ_ENGINE_FILES_FILES_H
#define SJ_ENGINE_FILES_FILES_H

#include <stdbool.h>
#include <stdint.h>

// [DR-1.0.1 #56] The size of FilesPlace's rel, its terminator included: a place inside a store has
// at most 79 characters.
#define FILES_REL_SIZE 80

// [DR-1.0.1 #56] TA-1.0.1.2 §4.4.1's types. The errors are DOS's codes, which the original's own
// checks show (TA-1.0.1 §4.3 rule 1).
typedef enum FilesStore {
    FILES_INSTALLATION,
    FILES_SAVE,
    FILES_CURRENT,
    FILES_HANDOFF,
    FILES_ROOT
} FilesStore;
typedef enum FilesError {
    FILES_OK = 0,
    FILES_NOT_FOUND = 2,
    FILES_PATH_NOT_FOUND = 3,
    FILES_ACCESS_DENIED = 5,
    FILES_INVALID_DRIVE = 15
} FilesError;
typedef struct FilesPlace {
    FilesStore store;
    char rel[FILES_REL_SIZE]; /* upper case, '\' between folders; "" for the store's folder */
} FilesPlace;
typedef struct FilesPlaces {
    const char *save_folder;
    const char *current_folder;
} FilesPlaces;

// [DR-1.0.1 #56] Resolves a name the game opens, creates, renames, deletes or lists by TA-1.0.1
// §4.3's first matching rule, lexically: no disk is touched (TA-1.0.1.2 §4.4.1, AD-8; D-8 to
// D-11). Letter case is ignored (ASCII a-z upper-cased) and '/' is taken as '\'. In order:
// - a letter and ':' first is a drive, and any but C: is FILES_INVALID_DRIVE before any other
//   check;
// - without a drive, exactly "ART\" and a shop's stock file name is FILES_CURRENT with that name;
// - without a drive and without '\', a name but "." and ".." is a bare name, checked as one 8.3
//   component and then sent by rules 2-5: FILES_CURRENT, FILES_HANDOFF, FILES_SAVE, and
//   FILES_INSTALLATION for a manifest name, else FILES_SAVE;
// - anything else is rule 1, a DOS path from C:\SPELLJAM: "." and ".." step, a ".." above C:\ is
//   FILES_PATH_NOT_FOUND; C:\SPELLJAM\<rel> is FILES_SAVE <rel>, C:\ FILES_ROOT "", C:\<name>
//   FILES_ROOT <name>, and C:\<other>\... FILES_PATH_NOT_FOUND.
// Components are checked left to right and the first failure decides: an invalid 8.3 component
// (empty, too long, a second '.', a character outside DOS's set, bytes 80h-FFh) is FILES_NOT_FOUND
// last and FILES_PATH_NOT_FOUND as a folder; a device name (CON, PRN, AUX, NUL, COM1-COM9,
// LPT1-LPT9, any extension) is FILES_ACCESS_DENIED anywhere (TA-1.0.1.2 Q-2); a trailing '.' with
// no extension is dropped ("S1." is "S1"). A path that would not fit 9 + 79 characters below C:\
// is FILES_PATH_NOT_FOUND, so a FILES_SAVE rel fits FILES_REL_SIZE. A FILES_SAVE or FILES_CURRENT
// place whose folder files_set_places has not set is FILES_PATH_NOT_FOUND. NULL name is
// FILES_NOT_FOUND. *out (may be NULL) is written only on FILES_OK.
// [DR-1.0.1 #184] TA-1.0.1.7 §4.2 (coding plan CP_184 D-3 to D-5): rule 3's names no longer hold
// TEMP.SJP, a bare name of the save folder. A device's name with the extension GSF or !GS as the
// last component of a FILES_SAVE place (a bare name rules 2-5 send there, or a path ending inside
// C:\SPELLJAM) resolves, so CON.GSF is FILES_SAVE "CON.GSF"; as a folder, with another extension
// or anywhere else (C:\CON.GSF, C:\OTHER\CON.GSF) it stays FILES_ACCESS_DENIED. A FILES_SAVE or
// FILES_HANDOFF place whose last component is ".GSF" or ".!GS", a save with no base, is
// FILES_NOT_FOUND, before the unset folder's check.
FilesError files_resolve(const char *name, FilesPlace *out);

// [DR-1.0.1 #56] Sets the save folder's and the current game's host folders for the process,
// copying both strings with the C library's malloc and freeing the copies they replace (D-12).
// NULL places, a NULL member, "" or a failed copy (logged) leaves that store unset.
void files_set_places(const FilesPlaces *places);

// [DR-1.0.1 #57] TA-1.0.1.2 §4.4.2-§4.4.3: the file layer over the stores (SJ_decomp
// docs/platform/files.md "Behavior"). Objects are the C library's malloc, never mem_alloc, and
// live until file_close or files_reset. Every "<NAME>" below is the name's canonical place in its
// store (FilesPlace.rel), or the name as given when it does not resolve; proc_fatal keeps 63
// characters of "<function> <NAME>". [DR-1.0.1 #184] A save's file is held under its stored name
// (TA-1.0.1.7 §4.2): a last component NAME.GSF of the save folder is the host file NAME_save.sav
// and NAME.!GS NAME_save.bak; in the hand-off store the entries NAME_SAVE.SAV and NAME_SAVE.BAK.
// Every call below, the DOS calls' included, opens, tests, removes and renames that stored name;
// <NAME> stays the game's.
typedef struct FILEOBJ FILEOBJ; /* opaque; its length at open: files_open_length */

// [DR-1.0.1 #57] Opens name by mode's first letter: 'r', 'c', 'w', anything else 'a' (D-4). NULL
// for a NULL name or mode, a name that does not resolve, FILES_ROOT, and every failure below but
// the fatal ones; a failed malloc of the object or its host path is error_exit(0x334).
// - Installation (read-only): 'r' and 'c' read the whole file now (content_load); a missing
//   optional name is NULL, any other failure proc_fatal(FATAL_FILE, 0, "<NAME>"); 'w' and 'a' are
//   proc_fatal(FATAL_PORT, 0, "file_open <NAME>").
// - Save folder and current game (disk stores; no host file is held open between calls): 'r' and
//   'c' need an existing file, 'c' reading it whole now; 'w' creates or empties it; 'a' creates it
//   when missing. A shop's stock file in the current game (a manifest name there) turns each NULL
//   into proc_fatal(FATAL_FILE, 0, "<NAME>").
// - Hand-off store: 'r' and 'c' need a named entry, 'c' copying its bytes; 'w' empties the named
//   entry in place or creates one; 'a' creates one when missing.
FILEOBJ *file_open(const char *name, const char *mode);

// [DR-1.0.1 #57] Closes f (NULL: nothing). A 'c' object that was written writes its bytes back
// first, at offset 0 of its file (neither created nor truncated) or into the hand-off entry it
// holds, growing it when shorter; a failed write-back is logged and ignored (D-8).
void file_close(FILEOBJ *f);

// [DR-1.0.1 #57] Reads count & FFFFh bytes at the position into buf and returns the count read,
// added to the position: at most what lies between the position and the end (a 'c' object's
// length). 0 for a NULL f (TA-1.0.1.2 AD-13 (d)) or a NULL buf with a nonzero count. A disk object
// reads a copy of its whole file, loaded by the first read that finds none; a failed load moves
// nothing, or is proc_fatal(FATAL_FILE, 0, "<NAME>") for a shop's stock file (D-5).
uint16_t file_read(FILEOBJ *f, void *buf, uint32_t count);

// [DR-1.0.1 #57] Writes count & FFFFh bytes of buf at the position and returns the count written,
// added to the position (D-5). An installation object is proc_fatal(FATAL_PORT, 0, "file_write
// <NAME>"). A 'c' object is marked written at every call and takes at most its length less the
// position. Otherwise a count of 0 writes nothing; an 'a' object writes at the end; a disk write
// goes to the host file at once, all or nothing, a gap past the end reading as zeros (AD-13 (e)),
// and drops the read copies of every object of that file; a hand-off write grows its entry. 0 for
// a NULL f or a NULL buf with a nonzero count.
uint16_t file_write(FILEOBJ *f, const void *buf, uint32_t count);

// [DR-1.0.1 #57] whence 0, 1, 2: from 0, the position, the current end (D-7). 0 for a NULL f; any
// other whence is proc_fatal(FATAL_PORT, 0, "file_seek <NAME>"). Not 'c': 0, or -1 with the
// position kept for a target below 0 or above UINT32_MAX. 'c' (TA-1.0.1.2 AD-3): whence 2, or a
// target taken as unsigned 32-bit at or past the length, returns 1 with the position kept; else 0.
int32_t file_seek(FILEOBJ *f, int32_t offset, int32_t whence);

// [DR-1.0.1 #57] The position as a signed 32-bit value; 0 for NULL.
int32_t file_tell(FILEOBJ *f);

// [DR-1.0.1 #57] 0; -1 for NULL and for a 'c' object, as the original. Writes reached their store
// at their call.
int32_t file_flush(FILEOBJ *f);

// [DR-1.0.1 #57] One byte; 0FFh when none is read (the end, NULL).
uint8_t file_getc(FILEOBJ *f);

// [DR-1.0.1 #57] file_seek(f, -1, 1) when f is not NULL, then c.
char file_ungetc(char c, FILEOBJ *f);

// [DR-1.0.1 #57] Reads one byte at a time while fewer than (uint32_t)(n - 1) were read, stopping
// after a newline, which is kept, and terminates the string right after the last byte read
// (TA-1.0.1.2 AD-13 (a)). NULL when no byte came before the newline or the end (an empty line
// reads as the end); buf when f or buf is NULL (D-7).
char *file_gets(FILEOBJ *f, char *buf, int32_t n);

// [DR-1.0.1 #57] file_open(name, "r") (NULL: NULL), mem_alloc(name, its length at open) (NULL,
// an empty file's included: error_exit(0x91D)), file_read of that length (its low word),
// file_close; returns the block.
void *file_load(const char *name);

// [DR-1.0.1 #57] The length f's file had at its open (FILEOBJ +12h); 0 for NULL.
uint32_t files_open_length(const FILEOBJ *f);

// [DR-1.0.1 #57] TA-1.0.1.2 §4.4.4: the DOS calls the game makes itself, 0 or -1 as Borland's
// (D-10); errno is not kept.
// files_access: mode other than 0 is proc_fatal(FATAL_PORT, 0, "files_access <NAME>"); 0 when the
// name is an existing file or folder (C:\ and C:\SPELLJAM included) or a named hand-off entry.
// [DR-1.0.1 #184] The file is tested under its stored name, the folder under the place's own rel,
// and a place whose last component is a device's name is never taken as a folder (CP_184 D-2).
int16_t files_access(const char *name, int16_t mode);

// [DR-1.0.1 #57] Removes a file of the save folder or the current game, or unnames a hand-off
// entry (objects holding it keep its bytes until they close). An installation name is
// proc_fatal(FATAL_PORT, 0, "files_unlink <NAME>"); -1 for a missing name, a folder, FILES_ROOT
// and an unresolved name.
int16_t files_unlink(const char *name);

// [DR-1.0.1 #57] Renames from to to. Either name in the installation is proc_fatal(FATAL_PORT, 0,
// "files_rename <NAME>"), from's first. -1 when either is unresolved or in FILES_ROOT, from is no
// file or named entry, or anything is at to (DOS's refusal). Within the hand-off store the entry
// changes its name in place; across stores the bytes are written to to and from is removed, a
// failure leaving from as it was and nothing at to.
int16_t files_rename(const char *from, const char *to);

// [DR-1.0.1 #57] TA-1.0.1.2 §4.4.5. Each file directly in folder becomes a named entry under its
// name ASCII upper-cased, replacing a named entry of that name (an entry objects hold keeps its
// bytes, unnamed). All or nothing: false, the store as it was, for NULL, a folder that cannot be
// listed, a file that cannot be read, or no memory (D-9).
bool files_handoff_import(const char *folder);

// [DR-1.0.1 #57] Makes folder (its parents too; an existing folder is accepted) and writes each
// named entry into it as <folder>\<NAME>; false at the first failure. Unnamed entries are not
// written.
bool files_handoff_export(const char *folder);

// [DR-1.0.1 #57] Closes every open object without a 'c' write-back and frees it (TA-1.0.1.2
// AD-16): app_start adds it to the resets before mem_reset. The named hand-off entries and the
// places stay; an unnamed entry goes with its last object. Safe with nothing open (D-11).
// [DR-1.0.1 #186] It also ends the directory search (CP_186 D-8): no FilesFind of a search before
// it finds anything after it.
void files_reset(void);

// [DR-1.0.1 #186] TA-1.0.1.7 §4.2: the game's five directory calls of row F2 as port functions
// that keep Borland's results (AD-3; CP_186 D-2 to D-9). Their state is the C library's malloc.
typedef struct FilesFind { /* Borland's ffblk as far as the game reads it, and the search's place */
    uint8_t ff_attrib;     /* 10h a directory, 20h a file */
    char ff_name[13];      /* upper case; "." or ".." */
    uint32_t search, next; /* port-only */
} FilesFind;

// [DR-1.0.1 #186] findfirst: 0 and the first entry in *ff, or -1 with *ff untouched (also for a
// NULL pattern or ff, which leaves the live search as it was). Otherwise the live search ends and
// a new one reads the directory once (D-7):
// - pattern is a directory and a name pattern, what follows its last '\' or '/' (else a leading
//   "X:", else the whole string). The directory with "." appended resolves by files_resolve, so it
//   is a folder: FILES_SAVE lists its host folder (its own rel), with "." and ".." (10h);
//   FILES_ROOT
//   "" (C:\) gives SPELLJAM (10h) alone; anything else, or a folder that cannot be listed, nothing
//   (D-2, D-3).
// - A host folder is an entry when C:\SPELLJAM\<rel>\<name>\. resolves, a host file
//   <NAME>_save.sav (case ignored) when C:\SPELLJAM\<rel>\<NAME>.GSF does; host names over 17
//   characters and every other host entry are none. ff_name is the resolved last component (D-4).
// - An entry is found when DOS's 8+3 search name matches it ('?' any character or none at a part's
//   end, '*' the rest of its part, a part's characters past its width ignored) and, for a
//   directory, attrib has 10h (D-5).
// - Entries come in strcmp order of their names, a folder before a file of the same name (D-6).
int16_t files_findfirst(const char *pattern, FilesFind *ff, int16_t attrib);

// [DR-1.0.1 #186] findnext: 0 and the next entry of ff's search as files_findfirst read it; -1
// with *ff untouched for NULL, a search that is not the live one, or past its last entry (D-7).
int16_t files_findnext(FilesFind *ff);

// [DR-1.0.1 #186] getdisk: 2 (C:; GD-1.0.1 PD-11).
int16_t files_getdisk(void);

// [DR-1.0.1 #186] setdisk: selects nothing, C: stays current; returns 3 for every drive (D-9).
int16_t files_setdisk(int16_t drive);

// [DR-1.0.1 #186] getcurdir: writes "SPELLJAM" (9 bytes) to dir and returns 0 for drive 0 or 3;
// -1 with nothing written for any other drive or a NULL dir (D-9).
int16_t files_getcurdir(int16_t drive, char *dir);

#endif
