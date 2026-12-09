"""Writes the story's emails, terminal commands and servers into the DataTables. Safe to run again: rows are replaced by name,
every other row is kept. Run with the editor closed:
  UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
"""
import json
import unreal

DIR = '/Game/Features/Computers/'
L = 'Incident.Legacy01.'
M = 'Incident.Migration.'
MT = 'Incident.Maintenance.'
tag = lambda name: {'TagName': name}

MAILS = {}
def mail(name, station, sent, sender, subject, order, arrival, body, delay=0):
    MAILS[name] = {'Sender': sender, 'Subject': subject, 'Date': sent, 'SortOrder': order, 'Body': body.strip(), 'ArrivalDelay': delay,
        'Availability': {'Scope': 'ListedComputers', 'ComputerIds': {'GameplayTags': [tag('Computer.' + station)], 'ParentTags': [tag('Computer')]},
            'ArrivalTag': tag(arrival)}}

# --- Why legacy01 must not restart
mail('Ray_Handover', 'Dan', 'June 12, 2009', 'Ray', 'My last day: inventory-sync', 2, L + 'UptimeSeen', '''
Dan,

Friday's my last day, so here's the handover for inventory-sync on legacy01.

It copies the stock counts from the warehouse to everything else: the website, shipping, purchasing, finance. If it stops, the whole company goes blind.

Good news: it has been running for nine days without a hiccup. Bad news: starting it is the fragile part. So don't. Leave it running and it will outlive us both.

I put the source code somewhere safe. Somebody will find it when they need it.

It's been a pleasure,
Ray
''')
mail('Ludovick_Lag', 'Ludovick', 'May 20, 2019', 'Ludovick (sent)', 'inventory-sync writes are lagging', 5, L + 'ProcessesSeen', '''
Dave,

My databases say inventory-sync is getting slower. Four seconds per write in January. Eleven in March. Forty last week. I drew a line through it. The line hits "never" around the first week of June.

It's your server, so I'm only reporting what the numbers say. The numbers say: it's dying.

Ludovick

> From: Dave
> It's been slow before.
''')
mail('Dave_DiskCleanup', 'Dave', 'October 14, 2013', 'Dave (sent)', 'Re: legacy01 disk full', 2, L + 'DeletedExeFound', '''
Nicolas,

Fixed. The disk was full of old builds, so I cleared 40 GB out of /opt/legacy. Nobody's touched that folder since Ray left.

inventory-sync didn't even blink. Still running.

Dave

---

Draft, never sent, October 15, 2013

Nicolas, about that cleanup. One of those "old builds" was the real one. I deleted inventory-sync. It only still works because it was already loaded in memory.

As long as legacy01 never restarts, nobody will ever know. If it restarts, it's gone.

I'll fix it properly when I get a quiet week.
''')
mail('Alex_LiftRefused', 'Alex', 'September 8, 2016', 'Dave', 'Re: Project Lift proposal', 2, L + 'DeletedExeFound', '''
Alex,

No. It works. Don't touch it.

Dave

> From: Alex
> Project Lift: let's move inventory-sync off legacy01 and onto a server that was built this century. I only need one reboot to make a copy of the disk. Ten minutes. What could go wrong?
''')
# --- The way out
mail('Dave_Confession', 'Player', 'Today', 'Dave', 'So you know', 100, L + 'CleanupRead', '''
Amino,

Monitoring shows a login on legacy01, and I'm guessing it's you. So by now you know what I did.

I've been meaning to fix it for six years. Turns out there's no quiet week.

Alex never gave up on replacing it. I said no every time, and now you know why. Whatever Alex found is on Alex's computer. I don't know the password, but Jeremy complains about everybody's. There's a password audit in Jeremy's mail. It says a little too much.

I won't make it in before 10:00. It's you.

Dave
Sent from my phone
''', 8)
mail('Alex_FoundCode', 'Alex', 'April 29, 2019', 'Alex (sent)', "Found Ray's code!", 10, L + 'CleanupRead', '''
Dave, Nicolas,

I FOUND IT. Ray's source code, ten years old, at git.bcl.local/legacy/inventory-sync. We don't need legacy01 at all. We can build a fresh copy!

I set up a new server for it: inv-new01. From the server room console:

connect inv-new01

The password is its asset tag, BCL and four digits. Every rack in the server room has a label with a server's name and its tag. Just find the right one. (Jeremy: see? I didn't write it down anywhere. You did.)

I left instructions on it, in README-alex.txt. Just say yes and I'll do it in an afternoon.

Alex

> From: Dave
> No.
''')
mail('Jeremy_Vlan', 'Jeremy', 'May 13, 2019', 'Jeremy (sent)', "Re: inv-new01 can't reach the database", 5, M + 'DbUnreachable', '''
Alex,

Not a bug. I don't recognize inv-new01, so its network port is in quarantine, like any other mystery machine. Fill in the form and I'll move it. It's in the queue for next week.

For my own notes, the change is made on the network switch, from the server room console:

connect net-core01
show ports
set port <port> vlan <number>

The network numbers (VLANs) are on the map on the server room wall.

Jeremy

PS: Yes, I changed the switch password again. No, I won't email it. You've stared at it every coffee break for a year: it's the world with two suns.

> From: Alex
> inv-new01 can't reach the database. Is the firewall eating my packets?
''')
# --- The 10:00 reboot
mail('Jeremy_PatchWindow', 'Jeremy', 'May 27, 2019', 'Jeremy (sent)', 'Patch window: Monday 10:00, all Linux hosts', 10, MT + 'NoticeSeen', '''
Team,

The patch for last month's security advisory goes out next Monday at 10:00. Every Linux host gets patched and rebooted by patch-agent. No action needed on your side.

On any host, shutdown --show tells you when its reboot is, and shutdown -c cancels it. Please don't.

If a host can't be rebooted, file an exception by Friday 17:00. No exception, no exemption.

Jeremy
''')
mail('PatchManager_Exceptions', 'Jeremy', 'May 31, 2019', 'Patch Manager', "Exceptions filed for Monday's window", 11, MT + 'NoticeSeen', '''
Exceptions on file for Monday 10:00:

db01, filed by Ludovick
db02, filed by Ludovick

Exceptions are now closed. All other hosts will be rebooted.

This is an automated message. Please do not reply.
''')
mail('Jeremy_RebootFaq', 'Jeremy', 'June 4, 2018', 'Jeremy (sent)', 'Re: why did my cancelled reboot come back?', 1, MT + 'CancelReverted', '''
Alex asked, so here it is for everyone.

Yes, you can cancel a scheduled reboot on the box. No, it won't stick. patch-agent checks every host and puts the reboot right back. We added that after half the fleet went two years without a patch.

Nothing stops it except an approved exception, and those close on Friday. So if a host matters, move its work somewhere else before its reboot. Then nobody cares when it goes down.

Jeremy
''')
mail('PatchManager_Reminder', 'Player', 'Mon 9:00 AM', 'Patch Manager', 'Reminder: maintenance reboot in 60 minutes', 101, MT + 'T60', '''
Scheduled maintenance begins at 10:00.

Hosts to be rebooted: 14
Exceptions on file: db01, db02
Hosts without an exception: legacy01 and 11 others

This is an automated message. Please do not reply.
''')
mail('Stephane_Blame', 'Player', 'Mon 9:01 AM', 'Stéphane', 'Who is Amino?', 102, MT + 'T60', '''
I just looked at the on-call sheet. It says the person responsible for our servers this morning is someone called Amino.

I don't know you. But at 10:30 I'm on a call with our biggest client, and either I tell them it's fixed, or I tell them your name.

Stéphane
Sales Director
''', 30)
mail('Nicolas_OnCall', 'Nicolas', 'May 31, 2019', 'Nicolas (sent)', 'On-call sheet for Monday', 5, MT + 'NoticeSeen', '''
Hi all,

Nobody wanted Monday morning, so I put Amino on the on-call sheet. Don't panic, it's only a name in a box. We'll all be in by 8.

What's the worst that can happen on a first day?

Nicolas
''')
mail('Dan_OnMyWay', 'Player', 'Today', 'Dan', "Running late", 99, L + 'Connected', '''
Hey Amino,

Some first day, eh? I won't make it in before 10:00. Long story. I'll tell you over that coffee.

You got into legacy01 on your own, so you're doing better than I did. Two things I've learned in 22 years. One: look before you touch. The Server Troubleshooting page on the wiki has the commands. Two: in this office, the real documentation is on sticky notes. Read the walls.

Dan
Sent from my phone
''', 60)
# --- Relief
mail('Relief_Shipping', 'Player', 'Today', 'Marc-André', "It's printing!", 110, M + 'TrafficSwitched', '''
The manifests are printing! All of them! The carrier is loading right now.

Whoever you are in there: thank you. There's a doughnut on dock 3 with your name on it.

Marc-André
''', 8)
mail('Relief_Sales', 'Player', 'Today', 'Stéphane', 'Re: Who is Amino?', 111, M + 'TrafficSwitched', '''
The client's order just went through.

I'll remember the name.

Stéphane
''', 16)
mail('Relief_Dave', 'Player', 'Today', 'Dave', 'Let it go', 112, M + 'TrafficSwitched', '''
I can see the traffic moving. You did it.

I told everyone not to restart that machine for six years. Turn it off. For good. It's earned the rest, and so have you.

Dave
Sent from my phone
''', 24)
# --- Ordinary life at BCL, from the start of the game
mail('Jeremy_Audit', 'Jeremy', 'May 6, 2019', 'Jeremy (sent)', 'Password audit: I am disappointed', 4, 'None', '''
Team,

I audited everyone's password. I won't write them here. I don't need to.

- Dan: you have to actually have one.
- Dave: locking it in a drawer is still writing it down.
- Alex: it's the word you yell at the end of every Project Lift meeting. You even drew the countdown on the whiteboard.
- Ludovick: it's your painting in the hallway. You hung it upside down, by the way.
- Nicolas: the painting of the city, near the printer. Take a few steps back and look at the windows.
- William: you never changed the new hire password. It's printed on the wiki, in Company Policies.

Please do better.
Jeremy
''')
mail('William_Tickets', 'William', 'May 31, 2019', 'William (sent)', 'My ticket stats :)', 5, 'None', '''
Hi Nicolas,

My week on the help desk:

Password resets: 31
"The printer is broken": 12
The printer was off: 11
Someone called to say the office is haunted because the lights flicker: 1

I told that last one it's probably the wiring. It is the wiring, right?

William
''')
mail('Ludovick_Lunch', 'Ludovick', 'May 24, 2019', 'Ludovick (sent)', 'To whoever eats my lunch', 4, 'None', '''
I keep records. Nine lunches since February. All on a Tuesday. All with the crusts left behind.

I have left a note on the fridge. It is the last polite one.

Ludovick
''')
mail('Nicolas_Budget', 'Nicolas', 'March 4, 2019', 'Finance', 'Re: Re: Re: New server budget', 2, 'None', '''
Nicolas,

We reviewed your request to replace the oldest servers. Since they have not failed in ten years, we see no reason to replace them.

Please resubmit if one of them fails.

BCL Finance
''')

COMMANDS = {}
def command(name, host, line, output, description='', aliases=(), alt='', alt_tag='None', always=False, by=(), reveals=(), reaches='None',
            requires='None', blocked='', alt_reaches='None', alt_reveals=(), source=''):
    COMMANDS[name] = {'Host': host, 'Command': line, 'Aliases': list(aliases), 'Description': description, 'Output': output.strip('\n'),
        'AltOutput': alt.strip('\n'), 'AltOutputTag': tag(alt_tag), 'bAlwaysKnown': always, 'RevealedBy': list(by), 'RevealsCommands': list(reveals),
        'ReachesTag': tag(reaches), 'RequiresTag': tag(requires), 'BlockedOutput': blocked, 'AltReachesTag': tag(alt_reaches),
        'AltRevealsCommands': list(alt_reveals), 'SourceLabel': source}

# --- legacy01
WIKI = dict(by=['Wiki/ServerTroubleshooting'], source='Server Troubleshooting')
command('Uptime', 'legacy01', 'uptime', 'up 3652 days, 4 hours\nLast restart: June 3, 2009', 'Show how long the server has been running.',
    reaches=L + 'UptimeSeen', **WIKI)
command('Ps', 'legacy01', 'ps aux', '''
PID   USER   COMMAND          STATUS
1042  root   inventory-sync   not responding
1377  root   patch-agent      waiting for 10:00
''', 'List the processes running on the server.', ['ps', 'services'], reveals=['Inspect', 'Curl'], reaches=L + 'ProcessesSeen', **WIKI)
command('Inspect', 'legacy01', 'inspect 1042', '''
Process 1042: inventory-sync
Program file: /opt/legacy/inventory-sync (DELETED)

WARNING: this program's file was deleted from the disk on October 14, 2013.
It is still running from memory. If legacy01 restarts, it is gone for good.
''', 'Inspect process 1042 (inventory-sync).', ['ls -l /proc/1042/exe', 'inspect inventory-sync', 'inspect'],
    reaches=L + 'DeletedExeFound', source='ps aux output')
command('Curl', 'legacy01', 'curl localhost:8080', 'inventory-sync v2.3: alive, but stuck. 14,212 updates waiting.',
    'Check whether inventory-sync answers.', ['test inventory-sync'], source='ps aux output')
command('LsLegacy', 'legacy01', 'ls', 'inventory-sync.conf\n(this folder is strangely empty)', 'List the files in this folder.',
    ['ls /opt/legacy'], always=True, reveals=['CatConf'])
command('CatConf', 'legacy01', 'cat inventory-sync.conf', '''
# inventory-sync, by Ray, 2009
# If you are reading this, hello. Please don't turn it off.
source   = warehouse
database = db01
''', 'Read inventory-sync.conf.', source='ls output')
command('ShutdownShow', 'legacy01', 'shutdown --show', '', 'Show the scheduled reboot.', by=['Mail/Jeremy_PatchWindow'], source="Jeremy's email")
command('ShutdownCancel', 'legacy01', 'shutdown -c', '', 'Cancel the scheduled reboot.', by=['Mail/Jeremy_PatchWindow'], source="Jeremy's email")

command('PowerOff', 'legacy01', 'poweroff', '', 'Turn legacy01 off for good.', source='switch traffic output')

# --- The console itself
command('LsLocal', 'Local', 'ls', 'notes.txt', 'List the files in this folder.', always=True, reveals=['CatNotes'])
command('CatNotes', 'Local', 'cat notes.txt', '''
Console rules, by Dan:
1. One server at a time. Type disconnect before you connect to another.
2. Passwords don't care about capitals or spaces. Neither do I.
3. Forgot what you can do? Type help.
4. Wash your mug.
''', 'Read notes.txt.', source='ls output')
command('ConnectNew', 'Local', 'connect inv-new01', '', 'Connect to the new inventory server.', ['ssh inv-new01'],
    by=['Mail/Alex_FoundCode'], source="Alex's email")
command('ConnectSwitch', 'Local', 'connect net-core01', '', 'Connect to the network switch.', ['ssh net-core01'],
    by=['Mail/Jeremy_Vlan'], source="Jeremy's email")

# --- inv-new01
BYE = dict(description='Close the connection and return to this machine.', aliases=['exit', 'logout'], always=True)
command('DisconnectNew', 'inv-new01', 'disconnect', '', **BYE)
command('LsNew', 'inv-new01', 'ls', 'README-alex.txt', 'List the files in this folder.', always=True, reveals=['CatReadme'],
    alt='README-alex.txt\ninventory-sync/', alt_tag=M + 'Cloned')
command('CatReadme', 'inv-new01', 'cat README-alex.txt', '''
HOW TO REPLACE LEGACY01 IN 5 STEPS, by Alex

1. clone inventory-sync       copy Ray's code here
2. configure inventory-sync   tell it where the database is
3. deploy inventory-sync      install it and start it
4. test inventory-sync        make sure it works
5. If the test passes, it tells you how to go live.

In that order! Project Lift forever.
''', "Read Alex's instructions.", ['cat readme', 'cat readme-alex', 'readme'], reveals=['Clone', 'Configure', 'Deploy', 'Test'], source='ls output')
R = dict(source="Alex's README")
command('Clone', 'inv-new01', 'clone inventory-sync', '''
Copying git.bcl.local/legacy/inventory-sync ...
Done. 41 files, last changed by Ray, June 12, 2009.
Last message: "good luck, whoever you are"
''', "Copy Ray's code to this server.", ['repository clone inventory-sync', 'git clone inventory-sync', 'git clone git.bcl.local/legacy/inventory-sync',
    'clone git.bcl.local/legacy/inventory-sync'], reaches=M + 'Cloned', reveals=['Configure'], **R)
command('Configure', 'inv-new01', 'configure inventory-sync', 'Using legacy01\'s settings: source = warehouse, database = db01\nConfigured.',
    'Set up inventory-sync on this server.', requires=M + 'Cloned', blocked='inventory-sync is not on this server yet. Clone it first.',
    reaches=M + 'Configured', reveals=['Deploy'], **R)
command('Deploy', 'inv-new01', 'deploy inventory-sync', 'Building ... OK\nInstalling ... OK\nStarting ... OK\ninventory-sync v2.3 is running on inv-new01. Test it before going live.',
    'Install and start inventory-sync.', requires=M + 'Configured', blocked='inventory-sync is not configured yet.',
    reaches=M + 'Deployed', reveals=['Test'], **R)
command('Test', 'inv-new01', 'test inventory-sync', '''
Program ........ OK
Warehouse ...... OK
Database db01 .. FAILED: unreachable

inv-new01's network port is blocked. Network ports are Jeremy's job.
''', 'Check that inventory-sync works here.', ['curl localhost:8080'], requires=M + 'Deployed', blocked='inventory-sync is not installed yet. Deploy it first.',
    reaches=M + 'DbUnreachable', alt='''
Program ........ OK
Warehouse ...... OK
Database db01 .. OK

ALL TESTS PASSED. To go live, type: switch traffic
''', alt_tag=M + 'VlanFixed', alt_reaches=M + 'Validated', alt_reveals=['SwitchTraffic'], **R)
command('SwitchTraffic', 'inv-new01', 'switch traffic', '''
Moving traffic from legacy01 to inv-new01 ...
Website ..... OK
Shipping .... OK
Purchasing .. OK
Finance ..... OK
14,212 waiting updates delivered.

inv-new01 is live. Nothing depends on legacy01 anymore.
It can rest now. Connect to legacy01 and type: poweroff
''', 'Move everyone from legacy01 to this server.', ['switch traffic to inv-new01', 'traffic switch'], requires=M + 'Validated',
    blocked='Refused: inventory-sync has not passed its test on this server.', reaches=M + 'TrafficSwitched',
    alt='inv-new01 is already live. legacy01 can be turned off.', alt_tag=M + 'TrafficSwitched', reveals=['PowerOff'], source='test output')

# --- net-core01, the network switch
command('DisconnectSwitch', 'net-core01', 'disconnect', '', **BYE)
PORTS = '''
PORT  MACHINE       VLAN  STATUS
11    db01          20    ok
12    legacy01      20    ok
13    break room    10    ok
14    inv-new01     %s    %s

VLAN names are on the map on the server room wall.
To move a machine: set port <port> vlan <number>
'''
command('ShowPorts', 'net-core01', 'show ports', PORTS % ('99', 'BLOCKED'), 'List the machines on the network.', always=True, reveals=['SetPort'],
    alt=PORTS % ('20', 'ok'), alt_tag=M + 'VlanFixed')
command('SetPort', 'net-core01', 'set port <port> vlan <number>', 'Replace <port> and <number> with real numbers.', 'Move a machine to another network.',
    ['set port', 'set port 14', 'set port 14 vlan'], by=['Mail/Jeremy_Vlan'], source="Jeremy's email")
command('SetPortRight', 'net-core01', 'set port 14 vlan 20', 'Port 14 (inv-new01) moved to VLAN 20. Status: ok\nThe new server can reach the database now.',
    reaches=M + 'VlanFixed')
for vlan, where in ((10, 'VLAN 10 is for office computers.'), (30, 'VLAN 30 is for the phones.'), (99, 'VLAN 99 is the quarantine.')):
    command('SetPortWrong%d' % vlan, 'net-core01', 'set port 14 vlan %d' % vlan,
        'Refused. %s inv-new01 could not reach the database from there.' % where)

HOSTS = {
    'legacy01': {'Password': 'Sync2009'},
    'inv-new01': {'Access': 'Password', 'Password': 'BCL-4207', 'ArrivalTag': tag(M + 'RepositoryFound'), 'UnlockTag': tag(M + 'NewServerConnected'),
        'Banner': "inv-new01 - Project Lift. If you can read this, Dave said yes!\nStart with: ls"},
    'net-core01': {'Access': 'Password', 'Password': 'Kepler16b', 'ArrivalTag': tag(M + 'DbUnreachable'), 'UnlockTag': tag(M + 'SwitchConnected'),
        'Banner': "net-core01 - BCL network switch. Jeremy is watching.\nStart with: show ports"},
}

def update(table_name, rows, extra=None):
    table = unreal.load_asset(DIR + table_name)
    text = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)
    text = text[0] if isinstance(text, tuple) else text
    old = json.loads(text)
    by_name = {r['Name']: r for r in old}
    for name, fields in rows.items():
        by_name.setdefault(name, {'Name': name}).update(fields)
    if extra:
        extra(by_name)
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(list(by_name.values()), ensure_ascii=True))
    assert len(unreal.DataTableFunctionLibrary.get_data_table_row_names(table)) == len(by_name), table_name
    assert unreal.EditorAssetLibrary.save_asset(DIR + table_name, only_if_is_dirty=False)
    unreal.log_warning('STORY %s: %d rows' % (table_name, len(by_name)))

def fix_mails(rows):
    def swap(name, old, new):
        assert old in rows[name]['Body'] or new in rows[name]['Body'], (name, old)
        rows[name]['Body'] = rows[name]['Body'].replace(old, new)
    swap('Dan_Legacy01Access', 'Sync2016', 'Sync2009')
    swap('Welcome_Nicolas', 'Your server room access card should be waiting in your desk drawer. If it isn',
         'Dave has your server room access card: it should be in Dave’s desk drawer, and the key is never far. If it isn')

update('DT_Mails', MAILS, fix_mails)
def fix_wiki(rows):
    row = rows['CompanyPolicies']
    line = 'New accounts start with the password <cmd>Hello-BCL</>. Change it on your first day. '
    if line not in row['Body']:
        assert 'Wear your badge' in row['Body']
        row['Body'] = row['Body'].replace('Wear your badge', line + 'Wear your badge')

update('DT_WikiPages', {}, fix_wiki)
update('DT_TerminalCommands', COMMANDS)
update('DT_TerminalHosts', HOSTS)
