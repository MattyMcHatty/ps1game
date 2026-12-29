#ifndef ANZU_GATE_MENU_H
#define ANZU_GATE_MENU_H

#include "render.h"

/* THE ANZU GATE'S PROMPT - Stairway to Heaven's anzu gate, before the Bird
   Cage (src/bird_cage.h). The user's brief, Dec 2026:

     A menu pops up, like the save menu (dimmed backdrop over the frozen room,
     bordered panel). The question FADES IN SLOWLY:

         "FROM HERE ON OUT THERE WILL BE NO TURNING BACK.
          ARE YOU SURE YOU WANT TO ENTER?"

     then the options YES and NO, NO highlighted first. NO returns to the room
     (the player stays in Stairway to Heaven); YES goes through the gate.

   Input is ignored until the question has fully faded in, so a hurried Circle
   cannot answer a question the player has not read. Cross and Start answer
   NO, as backing out of the save menu does.

   main.c owns the state: the anzu gate's trigger calls anzu_gate_menu_open()
   and sets STATE_ANZU_GATE_MENU, whose branch draws the frozen room, then
   update + draw here, and acts on the answer. */

#define ANZU_GATE_MENU_OPEN  0   /* still asking                              */
#define ANZU_GATE_MENU_YES   1   /* enter: the caller starts the transition   */
#define ANZU_GATE_MENU_NO    2   /* stay: the caller returns to the room      */

void anzu_gate_menu_open(void);        /* seeds the button edges, starts the fade */
int  anzu_gate_menu_update(void);      /* one of ANZU_GATE_MENU_*                 */
void anzu_gate_menu_draw(RenderContext *ctx);

#endif
