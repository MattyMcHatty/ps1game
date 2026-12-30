#ifndef TEXMGR_H
#define TEXMGR_H

#include <stdint.h>

/* Central registry for textures that must be RE-UPLOADABLE to VRAM without a
   mid-game CD read — i.e. textures a room/prop streams into a shared VRAM slot
   on a transition (see tools/TEXTURING_NOTES.txt: LoadImage is safe, CdRead is
   NOT, once the render loop is running).

   Each registered texture has its TIM HEADER read once at startup, so its
   tpage/clut are known for the life of the run. Its PIXELS are read off the
   disc at its upload on the transition and freed straight after (STREAMING,
   below - November 2026); only a texmgr_pin()ned texture keeps a RAM copy,
   for a pure LoadImage mid-room. The two sections after this one (BANKS,
   TEXTURES BY ROOM) describe what came before streaming; where they disagree
   with STREAMING, STREAMING is what the code does.

   Adding a new streamed prop/room texture is: texmgr_set_bank() + texmgr_register()
   at startup, texmgr_upload() on the transition, texmgr_tpage()/texmgr_clut()
   when drawing - plus texmgr_pin() if it is ever uploaded mid-room.

   ===========================================================================
   BANKS — WHY THE WHOLE MAP IS NO LONGER IN RAM AT ONCE
   ===========================================================================
   Until September 2026 a registration read its whole TIM at startup and NEVER
   FREED IT. That is a fine trade with five rooms and a bad one with twenty-
   eight: the game held 748 KB of a 937 KB heap — the kitchen wallpaper, the
   piano, the Rear Gate's grinders — permanently, including while the player was
   at the bottom of Asag's shaft where none of it can be drawn. Free-at-rest was
   145 KB, every new room made it worse, and the arena's boss model had about
   2 KB of headroom left.

   NOTHING ABOUT THE CONSOLE REQUIRED THAT. A CD read is perfectly legal during
   main's STATE_LOADING — that is where every room's 60-118 KB mesh comes from,
   behind the red loading screen. The resident copies were buying about a second
   of loading per transition, not correctness.

   So textures now belong to BANKS, and the game holds one bank at a time. The
   design is sound.c's `sfx_bank` table, deliberately — read the bank note in
   src/sound.h first, because every rule there applies here:

     - `banks` is a MASK, not a single value. A texture drawn in more than one
       area is tagged with all of them and is resident in each. ONE RAM copy,
       one id, one entry; it is simply not freed while any bank containing it
       is loaded.
     - TEXBANK_RESIDENT is 0, i.e. "no bank": never loaded by a bank select and
       never freed. Nothing uses it today and nothing should without a reason
       written down — a resident texture is charged to every area at once,
       which is the cost this whole mechanism exists to stop paying.
     - THE FAILURE MODE WAS SILENCE (before STREAMING; today a short mask only
       misplaces a PINNED texture). texmgr_upload() on an entry whose bank is
       not loaded did nothing, so the room drew with whatever the previous
       room left in that VRAM page: no crash, no message, and it looks like a
       texturing bug rather than a banking one. That is exactly sound_play()'s
       behaviour on an evicted clip and it has the same remedy — do not reason
       about the masks, CHECK them:

           py tools/check_tex_banks.py

       walks every *_upload_textures() call chain from every room, works out
       which modules each area actually reaches, and fails if a module's
       declared mask does not cover them. Run it after touching any uploader.

   THE PER-AREA SETS, as that tool reports them (September 2026):

       MANSION      456 KB      GARDEN       424 KB
       RABISU       206 KB      WEST GARDEN  256 KB
       ASAG           0 KB      CATACOMBS     72 KB
       ---------------------------------------------
       all at once  820 KB      <- what the old design held, always

   GRANULARITY IS PER MODULE, NOT PER TEXTURE, and that is a deliberate stop.
   The cost is visible in the table above: delivery_area is in four banks
   because the Garden Stairs borrow three of its five textures, and Garden
   Stairs is in four because the Delivery Area borrows one of its four. Going
   per-texture would shave perhaps 80-100 KB off the peak and would mean a mask
   on every row of every new_tex[] table in the game. The peak is 456 KB against
   937 KB of heap; spend that complexity when something needs it, not before.
   =========================================================================== */
typedef uint32_t TexBank;

#define TEXBANK_RESIDENT     0u         /* no bank: never loaded, never freed */
#define TEXBANK_MANSION      (1u << 0)
#define TEXBANK_GARDEN       (1u << 1)
#define TEXBANK_RABISU       (1u << 2)  /* the Garden Courtyard, i.e. the fight */
#define TEXBANK_WEST_GARDEN  (1u << 3)  /* the Stables and the Greenhouse       */
#define TEXBANK_ASAG         (1u << 4)  /* empty: that room streams its own art */
#define TEXBANK_CATACOMBS    (1u << 5)
#define TEXBANK_UNDERWORLD   (1u << 6)  /* Chapter 4, behind the Seal's white */
#define TEXBANK_CREDITS      (1u << 7)  /* the end credits (src/credits.c)    */

/* Tag every registration made AFTER this call. A module sets it at the top of
   its *_load_assets() and is not obliged to put it back — main() sets it again
   before each module — but the convention is to leave it alone, because
   forgetting is a silent mis-tag. Startup begins at TEXBANK_MANSION. */
void texmgr_set_bank(TexBank banks);

/* Register a texture at STARTUP. Reads and parses its TIM HEADER ONLY — one
   sector — so tpage/clut are correct from this moment for the rest of the run,
   and KEEPS NO PIXELS. The pixels arrive when a bank containing it is selected.
   Returns a texture id (>= 0), or -1 on failure. */
int texmgr_register(const char *filename);

/* Upload a registered texture's pixels (+CLUT if any). Inside the loading
   window (texmgr_room_select .. texmgr_loading_done) that READS THE TIM OFF
   THE DISC, uploads it and frees it again - see STREAMING below. Outside it,
   only a PINNED texture can be uploaded; anything else is a no-op that logs
   "TEXMGR: missed upload". The caller DrawSyncs first, as STATE_LOADING does. */
void texmgr_upload(int id);

/* Mark a texture as re-uploaded MID-ROOM (outside the loading window), so its
   pixels are HELD in RAM while a room the generated table gives it to is
   loaded. Call once, right after its texmgr_register(). Without a pin, a
   mid-room texmgr_upload() finds nothing to upload. See STREAMING below. */
void texmgr_pin(int id);

/* ===========================================================================
   STREAMING — WHY A ROOM NO LONGER HOLDS ITS TEXTURES (November 2026)
   ===========================================================================
   Holding a room's set (TEXTURES BY ROOM, below) still cost up to 238 KB of
   heap for the whole time the player stood in the Rear Gate - for pixels that
   were already in VRAM and that nothing would ever read again until the next
   door. The 21 Nov 2026 RAM audit walked the call graph from every
   texmgr_upload() caller: only TWO places in the game upload outside
   STATE_LOADING -

       attic_exit.c   the exit door's locked/unlocked art  (exit_door_puzzle)
       piano_props.c  the repaired piano keys              (piano_puzzle)

   so texmgr now STREAMS everything else: texmgr_upload() inside the loading
   window reads the TIM, LoadImages it and frees it, one texture at a time.
   The heap pays one TIM at the door instead of the whole set, and nothing at
   rest. Those four TIMs are texmgr_pin()ned and keep the old behaviour.

   THE COST IS DRIVE TIME AT THE DOOR: a set two rooms share is now read twice
   rather than kept. texmgr_loading_done() prints, per door,
       TEXMGR: room <n> streamed <reads> TIMs (<repeats> repeats, <f> failed) <bytes> B
   and that line is the number to look at before anyone argues about it.

   >>> A NEW MID-ROOM UPLOAD MUST PIN ITS TEXTURE. <<< Anything that calls
   texmgr_upload() from a room's update - a puzzle that swaps art, a door that
   changes - and is not pinned uploads NOTHING, and the log says
   "TEXMGR: missed upload <file>". The generated table still decides WHERE a
   pinned texture is held, so the room must be in its row
   (tools/gen_tex_rooms.py; a pinned miss prints "late load").
   See tools/RAM_AB_CHECKLIST.txt PART A.
   =========================================================================== */

/* ===========================================================================
   TEXTURES BY ROOM — WHAT REPLACED THE AREA AS THE UNIT (October 2026)
   ===========================================================================
   The banks above made the game hold one AREA at a time. That stopped being
   enough when Chapter 3 grew to thirty-four rooms: its one bank was 524 KB and
   set free-at-rest for the whole game, while no single room in it needs more
   than ~270 KB. So texmgr now holds exactly what the ROOM being entered uploads:

     - tools/gen_tex_rooms.py walks the same uploader call graph
       tools/check_tex_banks.py does, per room, and generates
       build/tex_rooms_gen.c — one row per TIM, naming the rooms that need it.
       CMake runs it on every build; nobody maintains the table by hand.
     - texmgr_register() finds its TIM's row and keeps that room mask. A TIM
       with no row falls back to its declared AREA mask (the old behaviour), so
       a missed row costs memory, never a texture.
     - texmgr_room_select() frees every entry the destination room does not
       need, then reads what it lacks. Entries two rooms share are neither
       freed nor re-read, so a door between rooms of one chunk of the map
       usually reads a few 18 KB TIMs, or nothing.

   >>> AND THE FAILURE IS NO LONGER SILENT ON A ROOM ENTRY. <<< From
   texmgr_room_select() until texmgr_loading_done(), an upload of an entry that
   is not held READS IT THEN AND THERE (a CD read is legal during STATE_LOADING)
   and prints "TEXMGR: late load" to the emulator log. A late load means the
   generator's table is short for that room: fix tools/gen_tex_rooms.py. Outside
   that window an unheld upload is still the silent no-op described above,
   which is why the generator must cover the few MID-ROOM uploads too.
   (Since STREAMING: every in-window upload reads, so "late load" now fires
   only for a PINNED texture outside its rows, and an unheld upload outside the
   window logs "TEXMGR: missed upload" instead of being silent.)

   The AREA masks (texmgr_set_bank) are kept: they are the fallback above,
   tools/check_tex_banks.py still checks them, and main.c's per-area lines
   (area_bank_of) still read them.
   =========================================================================== */
#define TEX_ROOM_WORDS 4   /* GameState bits: 128 states */

typedef struct {
    const char *tim;                  /* basename, upper case: "ADAPAA.TIM"  */
    uint32_t    rooms[TEX_ROOM_WORDS];
} TexRoomRow;

/* Make `room` the loaded set: free the pixels of everything it does not need,
   then read the pixels of everything it does that is not already held. Frees
   before it reads, always, because the heap top IS the stack
   (tools/DIAGNOSING_A_BOOT_CRASH.txt section 2). `area_bank` is the room's
   area, for entries the generated table does not name.

   >>> THIS TOUCHES THE DRIVE, so it is legal only where a CD read is legal —
   inside main's STATE_LOADING, and on the one title-exit path that skips it.
   <<< It brackets its own cdaudio_suspend/resume, and it opens the late-load
   window that texmgr_loading_done() closes. */
void texmgr_room_select(int room, TexBank area_bank);

/* Close the streaming window and print the door's "TEXMGR: room N streamed"
   line: from here texmgr_upload() of an unheld (unpinned) entry is a no-op
   that logs "TEXMGR: missed upload" (no CD reads mid-room). Call when the
   room's entry uploads are done. */
void texmgr_loading_done(void);

/* How many textures were late-loaded (see above). Zero in a correct build. */
uint32_t texmgr_late_loads(void);

/* How many times texmgr_upload() has been called on an entry whose bank is not
   loaded — i.e. how many times the silent failure above has actually happened.
   Zero in a correct build. Not wired to anything; it is here so that "the room
   is drawing the wrong texture" can be answered in one line from a debug
   overlay instead of by reading masks. */
uint32_t texmgr_missed_uploads(void);

/* The registration array: how many entries are used, how many there are
   (TEXMGR_MAX), and how many texmgr_register() calls were REFUSED because it
   was full. A refused registration returns -1 and that texture draws wrong in
   every room, so main() checks texmgr_refused() once the startup block is done
   and stops on a red screen if it is not zero. tools/check_texmgr_cap.py makes
   the same check at build time. */
int texmgr_registered(void);
int texmgr_capacity(void);
int texmgr_refused(void);

uint16_t texmgr_tpage(int id);
uint16_t texmgr_clut(int id);

#endif
