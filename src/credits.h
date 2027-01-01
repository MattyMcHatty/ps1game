#ifndef CREDITS_H
#define CREDITS_H

#include "render.h"

/* ============================================================================
   THE END CREDITS, AND THE NEW GAME PLUS SAVE THEY END IN
   ============================================================================
   Both endings arm it, in main.c's cutscene branches: the Anzu Enraged's death for
   a player without the Chamber of Destiny's prizes (src/anzu_boss2.h), and the
   Anzu Enlightened's for one with them (src/anzu_boss3.h).

   THE BAD ENDING, the first of those, plays its video (\FMV\BADEND.STR) instead of the
   FADE below, then goes on from WAIT: see bad_ending in main.c.

     FADE     over the room that armed it, still drawn but not updated: 4 s to the
              title screen's purple
     (main.c then throws the session away and enters STATE_CREDITS)
     WAIT     3 s of purple in silence. The textures load in it
     SCROLL   the Anzu Enraged's music, and the credits up from the bottom
     HOLD     the Electric Reload logo in the middle of the screen, 4 s
     OUT      it and the music fade together
     PAGES    Atomic Rounds are unlocked; you failed to save the world (only
              without the Tablet of Destinies); do you wish to save; are you sure
     CARD     the save menu, writing a NEW GAME PLUS (src/save_menu.h)
     DONE     main.c: the title

   THE GAME IS RESET BEFORE THE CREDITS, NOT AFTER, so that the save menu at the
   end has a brand new game to write.

   TO ADD A LINE, add a row to ROWS in credits_ovl.c; the scroll's length follows. To
   add a picture, see TEXTURES there. */

void credits_load_assets(void);        /* startup: register the bank's textures   */
void credits_upload_textures(void);    /* inside texmgr's loading window          */

/* The fade, over a room. */
void credits_fade_start(void);
int  credits_fading(void);
void credits_fade_update(void);
void credits_fade_draw(RenderContext *ctx);
int  credits_fade_done(void);          /* the screen is the title's purple        */

/* STATE_CREDITS. `with_tablet`: the player held the Tablet of Destinies. Read it
   BEFORE the reset. Starts the 3 s, so call it before the textures load. */
void credits_start(int with_tablet);
void credits_update(void);
void credits_draw(RenderContext *ctx);
int  credits_card_open(void);          /* the save menu is up: no soft reset      */
int  credits_finished(void);           /* leave for the title                     */

void credits_reset(void);              /* in reset_game()                         */

#endif
