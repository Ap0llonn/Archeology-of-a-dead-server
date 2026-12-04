# Wiki First 5 Minutes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fill `DT_WikiPages` with the five pages the player needs in the first 5 minutes.

**Architecture:** Content only. Rows are written to `/Game/Features/Computers/DT_WikiPages` through
unreal-mcp `DataTableTools` (`add_rows`, `set_rows`, `remove_rows`). No C++ changes.

**Tech Stack:** Unreal Engine DataTable (`FWikiPage`), wiki rich-text markup, UE automation tests.

**Spec:** `docs/superpowers/specs/2026-11-25-wiki-first-five-minutes-design.md`

## Global Constraints

- No page visible at start mentions legacy01, inventory-sync, Ray or Project Lift.
- Markup: only `<h1> <h2> <cmd> <muted> <warn> <link id="PageId">`, every tag closed with `</>`, no nesting.
- Every `<link id>` points to an existing row.
- All five pages: `Scope = AllComputers`, no `ComputerIds`, no `ArrivalTag`.
- Cast text stays pronoun-free. The guide (5 years old) names only Nicolas, Dave and Dan.

## Review Focus

1. Links to hidden or missing pages (e.g. `LegacyServers`, `MigrationPlan2017`). Expected: none from the five pages. Checked in Task 1 Step 3.
2. A `<link>` inside `<muted>` (nesting). Expected: the validator flags it. Covered by `ArchDeadServer.Wiki.ContentValidates`.
3. Sidebar order: Getting Started before IT Procedures, then Infrastructure, then Archive. Checked in Task 1 Step 4.
4. Escaped newlines: bodies must contain real line breaks, not the two characters `\n`. Checked in Task 1 Step 4.

---

### Task 1: Write the five pages

**Files:** Modify `Content/Features/Computers/DT_WikiPages.uasset`

- [ ] **Step 1:** `remove_rows ["Onboarding"]`; `add_rows ["NewHireGuide","CompanyPolicies","BasicCommands"]`.
- [ ] **Step 2:** `set_rows` with the fields and bodies below (Home and ServerTroubleshooting overwrite their existing rows).
- [ ] **Step 3:** Run the `ArchDeadServer.Wiki` automation tests. Expected: all PASS. Also grep every body for `id="` and confirm each target is one of the five rows.
- [ ] **Step 4:** Open the wiki in PIE on the player's station. Check the sidebar order, the line breaks, and that every link opens.
- [ ] **Step 5:** Save the asset (with PIE stopped). Leave it uncommitted unless the user asks.

#### Rows

| Row | Title | Category | Author | LastUpdated | SortOrder | Keywords |
|---|---|---|---|---|---|---|
| Home | BCL Wiki | (empty) | Nicolas | Last updated 2 years ago | 0 | home welcome start index |
| NewHireGuide | New Hire Guide | Getting Started | Dan | Last updated 5 years ago | 1 | new hire first day onboarding badge access card help desk who to ask |
| CompanyPolicies | Company Policies | Getting Started | BCL People & Culture | Last updated 4 years ago | 2 | policy policies acceptable use security password badge time off values |
| BasicCommands | Basic Commands | IT Procedures | Dan | Last updated 6 years ago | 6 | terminal commands help hostname whoami ls clear shell basics |
| ServerTroubleshooting | Server Troubleshooting | IT Procedures | Dan | Last updated 8 years ago | 10 | server unresponsive down slow restart reboot uptime processes ps |

#### Home
```
<h1>BCL Wiki</>
Welcome to the BCL Technologies IT wiki. Procedures, guides and how-tos for the IT team live here.

<h2>New here?</>
<link id="NewHireGuide">New Hire Guide</>   Start here on your first day.
<link id="CompanyPolicies">Company Policies</>

<h2>IT procedures</>
<link id="BasicCommands">Basic Commands</>
<link id="ServerTroubleshooting">Server Troubleshooting</>

<muted>Some pages haven't been updated in a while. If you find something wrong, fix it.</>
```

#### NewHireGuide
```
<h1>New Hire Guide</>
<muted>Written by Dan. Older than it looks, still mostly true.</>
Welcome to BCL IT. This is what I wish someone had told me on my first day. Read it once, then go poke around.

<h2>Your first morning</>
1. Log in to your workstation. Mail, Wiki and Monitoring are on your desktop.
2. Read your mail. Nicolas sends a welcome to every new hire.
3. Find your access card. It opens the server room. Don't lend it, don't lose it.
4. Open Monitoring and get to know what we run.

<h2>Who to ask</>
Something is broken: the sysadmins. Dave has probably fixed it before.
You can't get in somewhere: Security.
A user needs help: the help desk. Tickets land there first.
Anything else: Nicolas. Or me. I've been here the longest.

<h2>Monitoring</>
Monitoring shows every server BCL runs. Green is good. Yellow means someone should look. Red means someone should already be looking.
When a server goes red, an alert email goes to the whole team.

<h2>The terminal</>
Most real work happens in a terminal. You don't need to be a wizard. Start with <link id="BasicCommands">Basic Commands</>, and when a server acts up, read <link id="ServerTroubleshooting">Server Troubleshooting</> before you touch anything.

<h2>House rules</>
Write down what you change. Some of us never did. Learn from us.
<warn>Never restart a server just because it's slow. Find out what it's doing first.</>
Coffee in the break room is free. The good mugs are Dave's.

Done reading? Open Monitoring and have a look at what we run.
```

#### CompanyPolicies
```
<h1>Company Policies</>
<muted>Maintained by BCL People & Culture. Questions: extension 2200.</>

<h2>Acceptable use</>
Company computers are for company work. Don't install software IT hasn't approved. Never share your password, not even with IT.

<h2>Security</>
Wear your badge where it can be seen. Lock your screen when you leave your desk. Report a lost badge or access card to Security right away.

<h2>Time off</>
Ask your manager at least two weeks ahead. If you're sick, call or email your manager before your shift starts.

<h2>Our values</>
Be reliable. Be careful. Be kind.
```

#### BasicCommands
```
<h1>Basic Commands</>
The terminal looks scarier than it is. These few commands get you around on any machine. Every server also has its own tools, so when in doubt, ask it.

<h2>Getting around</>
<cmd>help</>   List the commands this machine understands
<cmd>hostname</>   Show which machine you're on
<cmd>whoami</>   Show which account you're logged in as
<cmd>ls</>   List the files in a folder
<cmd>clear</>   Clear the screen

<h2>Tips</>
Check <cmd>hostname</> before typing anything serious. Half the mistakes in this department happened on the wrong machine.
Start typing and the terminal suggests the rest. Press Tab to accept.

<muted>Server acting up?</> <link id="ServerTroubleshooting">Server Troubleshooting</>
```

#### ServerTroubleshooting
```
<h1>Server Troubleshooting</>
<muted>Last checked by Dan. Most of this still applies.</>
When a server stops answering, the worst thing you can do is restart it right away. Find out what it's doing first.

<h2>1. Is it alive?</>
<cmd>uptime</>   How long the server has been running
A server that has been up for a very long time hasn't been restarted in a very long time. Ask yourself why before you change that.

<h2>2. What is it running?</>
<cmd>ps aux</>   List running processes
Look for the program that's supposed to be there and note its PID, the number next to it. You'll need it.

<h2>3. Ask before you restart</>
Some old services only exist on one machine, set up by people who aren't here anymore. Find out who owns the server and ask them.
<warn>Never reboot a production server without knowing what's running on it.</>

<muted>New to the terminal?</> <link id="BasicCommands">Basic Commands</>
```
