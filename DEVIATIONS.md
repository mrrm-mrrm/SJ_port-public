# How the Port Differs from the Original

This port plays *Spelljammer: Pirates of Realmspace* (SSI and Cybertech, 1992) as the DOS original plays in its GOG release: the same rules, dice, pictures, texts and music, and the same saving and loading, though its save files are its own. This page lists, in plain words, every way it plays differently. Most items remove a bug of the original that crashed or froze the game, damaged its memory or your game's records, or came only from DOS. A few are decisions of the project's owner. The rest give a fixed value where the original used whatever happened to be in memory.

The list is derived from the port's game design, [GD-1.0.1](documents/features/GD_1.0.1_Faithful_Windows_Port.md): its [section 9](documents/features/GD_1.0.1_Faithful_Windows_Port.md#9-deviations-from-the-original), "Deviations from the Original", and its [section 13](documents/features/GD_1.0.1_Faithful_Windows_Port.md#13-broken-mechanics-register), the broken-mechanics register. Each item names its deviation there (PD-n). If this page and GD-1.0.1 ever disagree, GD-1.0.1 is right.

Bugs of the original that change how the game plays, rather than crash it or damage your records, are kept in this version so the game plays as it did. GD-1.0.1 section 13 lists them for a later version to fix.

The port runs natively on Windows without DOSBox. It reads the game's files from your GOG installation and never changes them. The picture is the original's, scaled whole at 4:3 into a resizable window, with Alt+Enter for full screen; closing the window quits at once without saving, as Ctrl+Shift+Esc did. It does not read `SOUND.CFG`: the music and the effects play through the machine's default audio device, and without one the game plays silent. These are how the port runs, not changes to the game (GD-1.0.1 RL-11, RL-12, RL-14, RL-17).

## Keyboard and mouse

- For now, with Num Lock on, holding Shift while you press a number or the point on the numeric keypad can type that number or point, where the DOS game gave the key's other function, such as Home on keypad 7: Windows can report Shift as released around those keys, and the port passes that on. With Num Lock off the keypad works as in the DOS game. The 2.x modernized port is planned to remove this difference. (PD-61)
- Keys typed while the game's timer is paused appear within 0.2 s; the DOS game could hold them for seconds. (PD-74)
- When you leave the mouse still, the DOS game stops showing its pointer after a while and shows it again when you move the mouse. In the port, how long that takes depends on timing you cannot see, and it can take more than ten minutes: left still over the navigation map, for example, the pointer can stay that long. Keeping it so is a decision of the project's owner. (PD-97)

## Starting a game

- PLAY GAME no longer asks for a word from the manual. (PD-8)
- PLAY GAME loads your last save from your save folder, never asks for a floppy disk and, when that save is gone or incomplete, opens the LOAD GAME list instead of freezing on "LOADING GAME..."; the port keeps its own record of your last save and does not take over the DOS game's. (PD-9)
- When a game file is missing or unreadable, the port names it in a message instead of crashing. (PD-26)

## Saves

- Your saves live in your own save folder outside the installation; in the game it appears as `C:\SPELLJAM`, the only folder at the top of drive C: (the top itself takes no saves); with more than 75 saves in a folder, the list shows the first 75 in alphabetical order, where the original showed the first 75 DOS found. (PD-10)
- Only drive C: exists: A:, B: and D: answer "Invalid drive", and no floppy is checked. (PD-11)
- Your saves are the port's own files: each is kept in your save folder under file names made of the save's name and an addition of the port's, while the game's save list still shows it as the original did, as `NAME.GSF`. The port does not take over, list or load the DOS game's saves, and its saves are not made for the DOS game to load. (PD-12)
- You can give a save a name DOS keeps for a device, such as CON, PRN, AUX, NUL, COM1–COM4 or LPT1–LPT3, and it is saved like any other: by DOS's rules the original sends a save of that name to the device and makes no save. (PD-70)
- The record of your last save holds the save's name and none of the leftover text the original wrote after it. (PD-13)
- A boarding leaves no temporary files behind, and a save named TEMP is an ordinary save that a boarding no longer destroys. (PD-7)
- A save named DEFAULT is an ordinary save: the game's own working files no longer overwrite its party, and creating a captain no longer deletes it. (PD-60)
- Long names typed into the file list no longer garble the path. (PD-22)
- A save that cannot be written completely says "SAVE FAILED." and changes nothing: a save of that name stays as it was and the last-save record keeps pointing at your previous save, where the original ended the program or silently kept half a save; after a failed save, SAVE AND QUIT CURRENT GAME does not quit and the DISK menu stays open, as after a cancelled save; a load that cannot read a complete save changes nothing, as if cancelled, where the original ended the program, froze on "LOADING GAME..." or emptied your party. (PD-25)
- Rarely, when a save fails and Windows also refuses part of undoing it, a file of the failed save can stay behind (for example while a virus scanner is still checking it), and a file of your earlier save, or the last-save record, can be left only under a backup name or, if that fails too, be lost; the file list does not show backup names, and the next save writing that file deletes its backup. (PD-25)

## Boarding fights and coming back from them

- Parley results 6 to 9, the surrender outcomes, end the fight as "both sides withdraw": your losses stand, no gold or cargo changes hands, and you are no longer dropped into the LOAD GAME list with a new game. (PD-1)
- The dead are removed from the enemy's crew after a fight, so boarding the same ship again meets only the living. (PD-2)
- Only the fight's results come back to your crew; values set just for the fight, such as the fight's armour class, no longer stick. (PD-3)
- A captain's log entry that is open when a boarding starts is completed as one line with its date. (PD-4)
- Each sailor returns to his own place in the crew with his own items; sailors are no longer doubled or brought back to life. (PD-5)
- Ammunition, quantities and charges used in a boarding stay used: your officers and sailors come back with what they held when the fight ended. Each boarding still first refills your officers' arrows, bolts and sling stones to 15–19, so an officer can come back with more ammunition than he boarded with. (PD-6)
- What you do to an officer's items in a boarding fight stays done: an item he drops on his character sheet (VIEW) stays dropped, and one he readies there stays readied, when you are back on your ship. In the original, the return to your ship put his items back as they were before the fight. Keeping them is a decision of the project's owner. (PD-95)
- A fight message, the short pause at the end of CONE OF COLD or the WAND OF FROST, the pause between the steps and the action of a computer-controlled figure, the short pause after a turn you play, or the display of a missile's or a spell's flight or of a lightning bolt no longer freezes the game when the fight's tick counter wraps. (PD-15)
- Talking after the last enemy has fallen, or after your side's level total has dropped to 0, no longer crashes the game with "Divide error"; the side that still has levels counts as far stronger. (PD-16)
- SLEEP aimed at an empty cell no longer ends the program; the spell is spent on nobody. (PD-17)
- Monsters no longer damage the computer's memory when they attack with natural weapons, another fighter's item when they use a PSI BLAST, or their own chosen item when they cast a spell. (PD-18)
- The crew list box keeps its background in a fight. (PD-23)
- An undead figure you destroy with TURN UNDEAD stays destroyed instead of coming back at the round's end. (PD-58)
- What a spell or item does to its user sticks: the POTION OF HEALING heals the officer who drinks it, a cleric's cure heals the cleric too, REMOVE CURSE frees the first member, HASTE from the BOOTS OF SPEED, STONESKIN, BLESS and PRAYER stay on the caster, and a USE or LAY ON HANDS no longer undoes the poison gas's damage. (PD-59)
- When you board a ship whose crew numbers 127 or more, as the HIVEMOTHER's can, every enemy crew member starts the boarding fight with the hit points the ship fight left it. The original wrote those of the 127th member onward to the wrong place in the crew's file, so those members fought as if never hit, and their hit points could overwrite two spell counts of the crew's first members. (PD-80)
- When you walk a ship's decks after a won fight or on a derelict and, at a locked door, pick the lock with moves to spare, fail to pick it or fail to SMASH it, one fight round still passes ("--- NEW ROUND ---") as in the original, but your walker then goes on from where they stand with the moves they had left; if that round wakes an enemy, the fight resumes as in the original, and once you win it the walk starts again as after any won fight. The original instead moved the walker back to where the walk began (on a derelict, into the wall at the map's corner), could hand the walk to another officer or to a character that does not exist, damaged the program's memory at every such try, and in a resumed fight copied each fighter, enemies included, over the walking officer's record. (PD-88)
- When the sailors who board number one more than a multiple of five (26, for example, board as five squads and one lone sailor), VIEW on the lone sailor shows the "SQUAD STATUS" box with his name, armour class and hit points, as for any squad of sailors, and in his own turn it no longer gives him back his moves. The original showed his character sheet with your first officer's items in place of his own, let you ready or drop them, wrote them back over that officer's items and damaged the program's memory, and the sailor then fought with that officer's items. Showing the squad box is a decision of the project's owner. (PD-89)
- A WAND OF FROST used by an officer of level 10 or 11 at some squares off the straight and diagonal lines (3 squares east and 1 south, for example) no longer freezes the game while its ice streams out: the trail of ice stops just past the cone's tip, the game carries on, and every figure the cone passed takes its cold damage as usual. Every other cone looks as in the original. (PD-91)
- An enemy spellcaster, or one of your officers whom QUICK has put under the computer's control, uses up the spell it casts. The original instead took each such cast, but a cure cast to heal its own side, from the first spell of the caster's list (a mage's BURNING HANDS, a cleric's BLESS), counting it down past 0 to 255, and never used up the spell cast: an enemy could cast its best spell turn after turn, and a mage officer could come back from the fight with 255 BURNING HANDS. Now a computer caster's spells run out as it casts them. (PD-92)

## Space, ship combat and the crew

- Animations no longer stall at midnight. (PD-14)
- Busy ship fights no longer overwrite the combat panel's icons and the ships' drawing offsets. (PD-19)
- A captain's log of 300 lines or more no longer overwrites its own lists. (PD-20)
- SELECT WEAPONS no longer changes a byte of the enemy ship. (PD-21)
- SELECT WEAPONS' TARGET changes the weapon on the row you chose, not another one, and every weapon row always shows its own weapon's target letter (H, C, R or W). In the original, on a ship with an empty weapon slot before a weapon, marking or unmarking a row could make it or a row next to it show another slot's letter, though the weapon's target had not changed; showing each row's own letter is a decision of the project's owner. (PD-51)
- At the start of each encounter every officer's conditions are cleared, as the sailors' are, not only the captain's. (PD-52)
- Hit points your sailors lose in a ship fight stay lost, as the officers' do; disengaging no longer restores them. (PD-53)
- A captured ship whose air is not fresh and lasts less than 4 days gets 4 days of it. (PD-54)
- Viewing a crew member whose maximum hit points have fallen to 0, with hit-point bars on, no longer crashes the game with "Divide error"; the bar shows full while the member has hit points left, else empty. (PD-64)
- Your ship exactly on the enemy ship's point, or on the spot where it was destroyed, for example brought there by a RAM or SHEAR order, no longer crashes the game with "Divide error": a RAM or SHEAR order is cancelled there and the ship flies on under your helm, and the fire arcs keep the values they had until the ships are apart again. (PD-67)
- When the ships touch (a ram, a shear or a crash) after your last sailor has died and every officer still alive holds a bridge post, the game no longer crashes with "Divide error": your ship's need of air counts as one sailor's, and the air is shared out as usual. (PD-77)
- A critical hit that kills a crew member ("CREW MEMBER KILLED!", on either ship) no longer freezes the game in a fight you began with two crew or fewer alive: nobody dies, no message is shown, and the fight goes on. (PD-78)
- A shear while both ships stand still no longer freezes the game: neither ship slides past the other, the shear's other results apply (the shake, the mixed air, the lost speed and its message), and the ships, still touching, then meet as a plain crash that pushes them apart. (PD-79)
- When a hostile captain agrees to talk after all and then has nothing to say ("FARE WELL, I HAVE NOTHING TO SAY.", or "FARE WELL, I HAVE TOLD YOU ALL I KNOW." from one who has told you everything), no reply menu appears and the parley goes on as after any finished talk; the original left a reply menu up although the talk was over. This is a decision of the project's owner. (PD-36)
- CARGO STATUS keeps and lists every line of your hold, however many there are (up to the hold's limit, PD-82), and its scroll bar works at any length. In the original, a hold of 705 lines or more, which buying without regard to the hold's space or pressing SPLIT can reach, or many SPLITs in one visit, overwrote memory outside the hold's lists. (PD-76)
- A hold has at most 32,767 lines, the most its count can state. SPLIT does nothing once your hold has 32,000 lines, which leaves room for cargo you take on later, and cargo that would become the 32,768th line is not added: the hold keeps its 32,767 lines, and cargo a tribute hands over at that point is lost. A shop will not sell you that line: it says "OUT OF CARGO SPACE.", the original's own message for a full hold, which the original never showed, and you pay nothing for that line or for the lines after it in the same purchase, which stay in the shop; the lines before it are bought. An enemy ship's trader (LETS TRADE) refuses the same way: you pay nothing, the cargo stays in its hold, and the trade's menu comes back. What the shop and the trader show is a decision of the project's owner. In the original the 32,768th line made the whole hold read as empty, and the next change to the hold saved it empty. Ordinary play comes nowhere near these numbers. (PD-82)

## Ports, shops and the tavern

- A shop that has nothing to buy from you closes its stock file, so the game can no longer run out of open files. (PD-24)
- Hiring sailors, or sailors leaving for lack of pay, no longer gives every sailor one sailor's items. (PD-44)
- Your ship carries at most 110 sailors, those knocked out included: with 5 knocked out you can hire only up to 105 healthy ones. The same limit holds when short wages paid from gold below 0 make sailors join instead of leave (the message then names a negative number leaving): no more join than there is room for. The original let more join, at the tavern on the largest ships when officers had died, or through such wages on any ship, and then wrote the hit points of every sailor past the 110th, the knocked-out ones too, over the enemy crew's. (PD-68)
- When the crew's wages come to 0 GP while your gold is below 0, as a sailor count below 0 and a sale to an enemy ship at a negative price can bring about, paying them no longer crashes the game with "Divide error": no sailor leaves, your gold comes to 0 and your prestige drops by 1, as after any short payment, and you leave port. (PD-84)
- An enemy ship with a crew of more than 120, such as the HIVEMOTHER's, keeps every crew member's hit points, and every crew member it counts is built as a real one; the original wrote those past the 120th over your first ship weapon, and counted a few it never created (up to 2, or 14 on HARD), whose hit points it read from that weapon. Building them changes that encounter's rolls and crew figures from the original's. (PD-69)
- Buying lowers the stock of the line you bought, not another line. (PD-46)
- Selling restocks the thing you sold; a ship weapon, a hull or a helm no longer restocks a different item. Selling a HIVEMOTHER's or a GOLLY WASHER's hull, which no shop sells, adds nothing to the shipyard's stock; the original added a piece of armour (BRIGANDINE or BRONZE PLATE MAIL). You are paid as in the original. (PD-47)
- A shop's SELL list shows everything you can sell there, however many lines your hold has, and its scroll bar works at any length. In the original, a list of more than 50 entries, such as a warehouse's SELL CARGO with more than 50 lines in your hold, overwrote memory the game was still using. (PD-83)
- A ship weapon you buy needs its own crew and uses its own firing mode and group, not the previous weapon's. (PD-49)
- A helm bought into an empty slot works as that helm; the ship's speed and specifications follow it. (PD-50)
- ESC in the trade menu before any choice just shows the menu again. (PD-37)
- A weapon repair closed by Enter costs the total of the weapons marked at that moment, still without a gold check; Enter marks the list's first weapon as it closes the list, so that one is always paid for and repaired. A double click only marks or unmarks a weapon. (PD-38)
- Delivering a cargo job no longer throws away cargo left in your hold. When the original cleared the delivered lines out of the hold, it could also drop the hold's last line, whatever it held: after you took a job of two lines, bought cargo and delivered the job, delivering your next job threw that cargo away. The port clears out only emptied lines; as in the original, an emptied line can still stay in the hold. (PD-87)

## Trade, loot and missions

- A tribute's cargo transfer hands over only the agreed share; part of a cargo no longer ends up on both ships. (PD-45)
- A tribute that takes all of one side's cargo, as when you agree to "I WANT ALL YOUR GOLD AND CARGO!", leaves that side an empty hold. The original deleted the hold's file instead: with yours gone, your next save, boarding or the game's finale ended the program, and a later tribute from the emptied side could fill both holds with stray data. (PD-81)
- GET SHIP WEAPONS takes the weapon on the row you chose. (PD-56)
- GET CARGO takes every cargo while there is room (in the original this depended on stray memory), and what you take leaves the enemy's hold. (PD-42, PD-57)
- GET CARGO lists every line of the enemy's hold, however many there are, and its scroll bar works at any length, as CARGO STATUS and a shop's SELL list do (PD-76, PD-83). An enemy's hold gets that long when you SPLIT your cargo into hundreds of lines, give a ship all of it as tribute ("I WANT ALL YOUR GOLD AND CARGO!"), and then chase, board and loot that ship. In the original, the scroll bar of a list of 902 lines or more behaved as stray memory decided, and a list of 16,384 lines or more overwrote memory outside the list. (PD-94)
- A ship mission remembers the planet it was given: the mission ship is looked for there, and the briefing names it where it names the mission's first planet. (PD-55)
- After a reward, the mission just done is the one marked as used; every new offer still clears the marks, so missions still repeat. (PD-48)

## Values the original left to stray memory

These rules read memory the original never set, so their results depended on whatever was there. The port gives each a fixed value and rolls no extra dice:

- A thief's saving throw against spells, clouds, paralysis, confusion and fear starts at 15 and falls by about one point every 2.6 levels. (PD-27)
- A saving throw against LIGHTNING BOLT, whether a mage casts it or it comes from a WAND OF LIGHTNING or a JAVELIN OF LIGHTNING, starts at the tabletop rules' saving throw against rods, staves and wands, 16 for warriors, multi-class characters and monsters, 11 for a mage and 14 for a cleric or a thief, and falls by about one point every 1.5 levels for warriors, multi-class characters and monsters, every 2.4 for a cleric and every 2.6 for a mage or a thief. (PD-90)
- SPIRITUAL HAMMER always deals 2 damage. (PD-28)
- MIRROR IMAGE lasts the average of its dice: 3 at caster levels 1–2, 4 at 3–5, 5 at 6–8, 6 at 9–11, 7 at level 12. (PD-29)
- A ranger losing a level loses hit points on a d10, like the other warriors. (PD-30)
- Dexterity above 18 gives +3 to hit with missiles. (PD-31)
- A confused fighter stumbles in any of the eight directions alike: the slot of its direction table that the original left to stray memory holds south-west, the direction the original's draw never reached. (PD-32)
- A monster fleeing a cloud plans its path to keep away from a fixed spot in the map's top row. (PD-33)
- A monster that finds no one to go after looks for the nearest door to head for. Where that search reaches above or below the deck map, the port finds no door; the original read stray memory there, which could send the monster toward a door that does not exist. Past the map's left or right edge the search reads, as in the original, the far end of the row before or after. (PD-93)
- After a won fight with no able officer among the first ten figures, the eleventh figure becomes the walker. (PD-34)
- The shield check looks only at a fighter's own items. (PD-35)
- The second-chance talk of a parley, when a hostile captain agrees to talk after all before any parley has yet set which replies the menu offers, shows the replies of that talk. (PD-36)
- A dwarf's failed USE with nothing chosen names no item. (PD-39)
- STAR WOLF's RAM line on the ship's specifications is blank instead of garbage. (PD-40)
- Enter in a long message box with QUIT and MORE turns the page. (PD-41)
- An enlarged, mirrored picture no longer reads past its end on its last row; it reads its own first, transparent pixel there. (PD-43)
- A `~` typed as the 24th or 25th character of a captain's name (the crew list) or among its 16th to 22nd characters (the ASSIGN OFFICERS list), or among the last three characters of a save's name (the save list), no longer lets that list draw, in that name's row, stray characters taken from memory outside the game's font; the same holds for a folder in your save folder whose name ends in `~`. (PD-62)
- Dexterity above 18 improves armour class by 4, as 18 does; ARMOUR cast on such a character gives the armour class it gives at 18. (PD-63)
- A level-10 cleric's or paladin's spell screens show 0 as their sixth count instead of a number from stray memory. (PD-65)
- When your last save's full name as the game shows it, `C:\SPELLJAM\` and its folders included, is 60 characters or longer, PLAY GAME opens the LOAD GAME list instead of trying a save named partly by stray memory. (PD-66)
- When a path you type into the file list names a save rather than a folder, such as `C:\SPELLJAM\S1.GSF`, the list shows "None" in its usual colour, where the original showed text left over from the previous list and could write into stray memory. (PD-71)
- When every line of a store's, shipyard's or warehouse's stock is sold out, as after you buy all of ALDO'S SUPPLIES' goods at Clive's Den and press BUY there again the same week, the BUY list shows "None" in its usual colour and COST shows 0; ADD says "NO MORE IN STOCK.", SUB does nothing, and OK or EXIT buys nothing. The original showed text and a price left over in memory there, and its ADD and SUB could crash the game or damage its memory. (PD-85)
- When the shipyard can list none of your damaged ship weapons, as when the only damaged one is the fourth weapon of a captured STAR OF GLYTH whose first three you sold, REPAIR SHIP'S ARMAMENT says "NO SHIP WEAPONS DAMAGED" and you are back at the shipyard; that weapon stays damaged. The original opened its weapons list empty, with a name and a COST left over in memory. (PD-86)
- When you loot a ship whose hold is empty, GET CARGO shows the word "NONE" in dark blue every time. The original took that word's colour from stray memory: it was dark blue in a recorded run of the original, and could have come out dark grey in another. (PD-96)
- A double click on a list whose second release lands just outside the list, as when the pointer slips past its edge, does nothing: nothing is chosen, and the highlight and the scroll knob stay where they were. The original chose a row that does not exist: the file list could then put text from stray memory into FILE or the path and draw its scroll knob off its track, and the spell and item lists read stray memory the same way. (PD-72)
- PAGE UP on a list never puts the highlight before the first row; it goes to the first row instead. The original could do it in the file list after you opened a folder or a drive with the mouse while the list was scrolled a page or more down: the highlight vanished, the scroll knob left its track, and ENTER or UP then read stray memory. As in the original, such a mouse choice can still leave the new list scrolled, even blank; PAGE UP or HOME brings its first row back. (PD-73)
- In a ship fight, when neither the sun nor a planet is in view, the height at which the enemy's small-arms shots level off is worked out from the sun's picture, as if the sun had just been drawn; the original worked it out from stray memory in such a frame. (PD-75)
