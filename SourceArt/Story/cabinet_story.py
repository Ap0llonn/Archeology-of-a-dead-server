"""What is hidden in the office's desk drawers and cabinets: environmental story, no puzzle clues.

Every item is a pickup that goes in the inventory and can be read there, like the sticky notes.
Nothing here gives a password or a command, so the puzzles stay where they are.

Each item: id, owner (whose desk, or which cabinet), name, short description, label (what is written on the
object itself: at most 4 lines of 18 characters), text (what the inventory shows when it is read).
Game day: Monday, June 3, 2019. BCL is a warehouse company. Ray left on June 12, 2009.
"""

ITEMS = [
    # --- Dan: 22 years at BCL, the one who keeps everyone going
    ('DanPhoto', 'Dan', 'Old photo', 'A faded photo from an office party',
     'BCL Christmas\n2008',
     '''A photo of an office party. Paper hats, a cake shaped like a server rack.
Dan, much younger. Dave, with hair. Between them, a man in a reindeer sweater, giving the camera a thumbs up.

On the back, in blue pen:
"Christmas 2008. Same time next year! - Ray"

Ray left in June.'''),
    ('DanPin', 'Dan', 'Service pin', 'A small box, never opened',
     '20 YEARS\nOF SERVICE\nBCL',
     '''A small velvet box with a gold pin inside, still in its plastic.

The card says: "Dan, 20 years at BCL. Thank you for keeping the lights on. - Management, 2017"

Under it, in Dan's handwriting: "The lights still flicker."'''),

    # --- Dave: the man who deleted inventory-sync and never found a quiet week
    ('DaveTodo', 'Dave', "Dave's to-do note", 'A sticky note, re-dated many times',
     'FIX /opt/legacy\n(quiet week)',
     '''FIX /opt/legacy (quiet week)

Underneath, each date crossed out and replaced by the next one:
Oct 2013
Jan 2014
After the holidays
Summer 2015
After Alex's thing
2017???
After the audit

The last line is not crossed out. It just says: "soon".'''),
    ('DaveReceipt', 'Dave', 'Pharmacy receipt', 'Crumpled, from Saturday',
     'PHARMACIE\nSAT JUN 1 2019',
     '''PHARMACY - Saturday, June 1, 2019

Antacid tablets, 3 boxes ..... $17.97
Sleep aid ......................... $9.49
Chocolate bar .................. $1.79

TOTAL ............................ $29.25

Thank you! Have a relaxing weekend!'''),

    # --- Alex: Project Lift, forever
    ('AlexProposals', 'Alex', 'Project Lift proposals', 'Seven stapled versions of the same proposal',
     'PROJECT LIFT\nv7 (FINAL)\n(FINAL FINAL)',
     '''PROJECT LIFT: move inventory-sync to a server built this century.

Version 7. Versions 1 to 6 are stapled behind it.

Every version is a little shorter than the last. Version 1 has 22 pages, diagrams and a budget. Version 7 has one sentence: "One reboot. Ten minutes. Please."

Dave's answer is written in the margin of every single one, in red:
"No."'''),
    ('AlexPatch', 'Alex', 'Mission patch', 'An embroidered patch, home made',
     'PROJECT LIFT\nCREW',
     '''An embroidered patch, the kind astronauts wear. A small rocket leaves a grey box labelled "legacy01" behind.

Around the edge: "PROJECT LIFT - CREW OF 1"

There are five more in the bag. Alex ordered one for everyone on the team. None of them were given out.'''),

    # --- Ludovick: databases, records, and a lunch thief
    ('LudovickLog', 'Ludovick', 'Lunch incident log', 'Columns, dates, and suspicion',
     'INCIDENT LOG\nLUNCH\nCONFIDENTIAL',
     '''LUNCH INCIDENT LOG - kept by Ludovick

Feb 5 (Tue) ... ham sandwich ......... crusts left
Feb 19 (Tue) .. tuna sandwich ........ crusts left
Mar 12 (Tue) .. leftover lasagna ..... fork left
Apr 2 (Tue) ... ham sandwich ......... crusts left
(five more, same pattern)

Profile of the suspect:
- Works on Tuesdays
- Does not like crusts
- Is not Dan (Dan brings soup)

Next step: label sandwich "DATABASE BACKUP - DO NOT EAT".'''),
    ('LudovickChart', 'Ludovick', 'Hand-drawn chart', 'A graph on graph paper, very neat',
     'inventory-sync\nwrite delay\n2019',
     '''A chart drawn with a ruler. "inventory-sync: seconds per write."

January: 4
March: 11
May: 40

A dotted line continues the curve up and off the page. Where it leaves the paper, Ludovick wrote: "never (first week of June)".

Pinned to it, a sticky note: "Showed it to Dave. He said it's been slow before."'''),

    # --- Jeremy: network, security, disappointment
    ('JeremyEnvelope', 'Jeremy', 'Sealed envelope', 'Thick, and labelled in capitals',
     'CONFISCATED\nDO NOT OPEN',
     '''A thick envelope, sealed with too much tape.

"CONFISCATED: passwords found stuck on monitors, under keyboards and inside mugs. 2017 to 2019. 47 notes."

Written smaller, at the bottom:
"I have read all of them. I am disappointed in all of you. - J."'''),
    ('JeremyLabels', 'Jeremy', 'Label maker strip', 'A long strip of printed labels',
     'DO NOT UNPLUG\nDO NOT UNPLUG\nDO NOT UNPLUG',
     '''A strip of labels, freshly printed and never cut:

DO NOT UNPLUG
DO NOT UNPLUG
NOT A SHELF
THIS MEANS YOU, WILLIAM
DO NOT UNPLUG
YES, THIS ONE TOO'''),

    # --- Nicolas: the manager who put Amino on the on-call sheet
    ('NicolasChecklist', 'Nicolas', 'Onboarding checklist', "Amino's first day, half done",
     'NEW HIRE:\nAMINO\nMon June 3',
     '''FIRST DAY CHECKLIST - Amino - Monday, June 3

[x] Desk
[x] Computer and login
[x] Put on the on-call sheet (just a name!)
[ ] Server room access card (ask Dave)
[ ] Office tour
[ ] Welcome coffee with Dan
[ ] Explain legacy01 (maybe week 2)'''),
    ('NicolasMemo', 'Nicolas', 'Old memo from Finance', 'Yellowed, from 2009',
     'BCL FINANCE\nJULY 2009',
     '''MEMO - BCL Finance - July 2009
To: Nicolas, IT
Re: Replacement for Ray

After review, Ray's position will not be filled. From what we understand, his systems now run by themselves.

Please confirm we can also cancel his server maintenance contract.

Across the top, in Nicolas's handwriting: "They did."'''),

    # --- William: the help desk
    ('WilliamScript', 'William', 'Help desk script', 'A laminated card with a flow chart',
     'HELP DESK\nSCRIPT v3',
     '''HELP DESK SCRIPT (by William)

1. Is it plugged in?
2. Is it turned on?
3. Is it the printer? See 2.
4. Have you tried turning it off and on again?
   EXCEPT legacy01. NEVER legacy01. (Dave said)
5. Caller says the office is haunted: "It's the wiring."
6. Still haunted: transfer to Jeremy.'''),
    ('WilliamCandy', 'William', 'Bag of candy', 'Half empty, hidden under a manual',
     'EMERGENCY\nCANDY',
     '''A bag of sour candy with a label taped on it: "EMERGENCY CANDY. For password resets 30 and up."

It is half empty. It is only Monday.'''),

    # --- Amino's own desk: the new hire
    ('AminoWelcome', 'Player', 'Welcome pack', 'Left for you in your drawer',
     'WELCOME TO BCL\nAMINO!',
     '''A welcome pack: a BCL lanyard, a pen that doesn't write, and a card.

"Welcome to the team, Amino!
Mondays are quiet here, so take your time and settle in.
- Nicolas

PS: Don't worry about the on-call sheet. Nothing ever happens."'''),

    # --- Left cabinet, the printer corner (files)
    ('RayManual', 'CabinetFiles', 'Operations binder', 'A dusty binder, labelled by hand',
     'inventory-sync\nOPERATIONS\nRay, 2009',
     '''inventory-sync - OPERATIONS MANUAL
by Ray, 2009

Page 1:
"Starting inventory-sync is the fragile part. Start it once. Then never again."

Pages 2 to 60 are blank.

On the inside of the back cover, in pencil: "If you are reading this, I'm sorry. Look for the code. - R"'''),
    ('PrinterLog', 'CabinetFiles', 'Printer service log', 'A clipboard, mostly complaints',
     'PRINTER LOG\nwrite it down!',
     '''PRINTER SERVICE LOG

2014-03-02 Paper jam - Dave
2016-11-18 Paper jam - Alex
2018-07-09 Paper jam, again - Alex
2019-02-11 "Broken" - it was off - William
2019-02-25 "Broken" - it was off - William
2019-03-04 "Broken" - it was off - William
(eight more, same handwriting)
2019-05-31 Printed 400 pages of the patch notice. Who did this. - Jeremy'''),

    # --- Right cabinet, under the night city painting (doors)
    ('RayCard', 'CabinetDoors', 'Farewell card', 'A big card, signed by everyone',
     'GOOD LUCK RAY!',
     '''A big card with a cartoon rocket on it. "GOOD LUCK RAY!"

"Don't be a stranger! - Dan"
"Who's going to start things now? (joke) - Dave"
"Thanks for the database tips. - Ludovick"
"Good luck out there. - Nicolas"

The card was never given. On the envelope: "Ray left early on Friday. Mail it?"'''),
    ('XmasLights', 'CabinetDoors', 'Box of holiday lights', 'With a warning taped on top',
     'XMAS LIGHTS\nDO NOT PLUG IN\nSERVER ROOM',
     '''A box of tangled holiday lights.

Taped to the lid:
"Christmas 2012. DO NOT plug these into the server room circuit again. It took the whole floor down and legacy01 almost with it.
- Jeremy"

Under that, in different handwriting: "almost :)"'''),
]
