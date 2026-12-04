# Terminal OS (server room console): Design

Date: 2026-11-28
Status: approved by user 2026-11-28
Related: [Terminal accessibility spec](../../design/terminal-accessibility-spec.md) (authoritative where this doc is silent), [Wiki app design](2026-11-20-wiki-app-design.md), [Wiki first five minutes](2026-11-25-wiki-first-five-minutes-design.md)

## 1. Intent

The player investigates `legacy01` from a terminal. The terminal must feel like a real shell
without asking the player to know Linux. **The user's idea: the player either types a command,
or clicks it in a Command Notebook of commands he already knows and it runs.** Clicking is the
non-technical path; typing stays open for players who know what they're doing.

The terminal is **not an app on the Binux workstations**. It is a separate, terminal-only OS on
a computer in the **server room** (behind the access card reader). From its local prompt the
player connects to servers. Only `legacy01` lets him in, and only after he finds its password
in an old email from Dan.

## 2. Goals

1. **A terminal computer in the server room.** Same computer mesh as the office stations, new
   Blueprint `BP_TerminalComputer`, carrying the `AC_TerminalOs` component instead of
   `UOperatingSystemComponent`. It boots straight to a full-screen console: no desktop, no windows.
2. **Type or click.** A prompt line accepts typed commands (Enter runs). A **Notebook panel**
   on the right lists known commands; clicking one runs it immediately. The command "types
   itself" at the prompt quickly (my call: about 40 characters per second, any key or click skips),
   then its output appears, so the transcript always reads like a real shell.
3. **Typing reaches everything; the notebook shows only what's discovered.** Any command valid
   on the current host works when typed, discovered or not (spec §2.3). The notebook lists only:
   - a few **always-known basics** (`help`, `clear`, `hostname`, `whoami`, `ls`, `connect`, `disconnect`), and
   - commands **revealed** by reading a mail or wiki page, or by the output of another command
     (for example running `ps aux` on legacy01 reveals `inspect 1042`).
   Newly revealed entries are marked "new" until clicked or typed once.
4. **Notebook entries are complete commands** (`inspect 1042`, never `inspect <pid>`). Each
   shows the command, a one-line plain-language description, and where it was found
   ("from: Server Troubleshooting", "from: ps aux output"). Entries are grouped by source.
   Only entries valid on the **current host** are shown (local prompt vs legacy01).
5. **Connecting to servers.**
   - `connect <host>` (alias `ssh <host>`) from the local prompt.
   - Any known server other than legacy01 → `Access denied: unauthorized.`
   - Unknown name → `Host not found: <name>.`
   - Before `Incident.Legacy01.Start`, `connect legacy01` answers `Host not found: legacy01.`, exactly
     like an unknown name (user decision: the story order holds even on a replay). Hosts carry an
     `ArrivalTag`; a host whose tag isn't reached yet doesn't exist to the terminal.
   - `legacy01`, first time → `Password:` prompt (input masked). Correct → `Connected to legacy01.`
     and the prompt becomes `legacy01$`. Wrong → `Access denied.`, back to the prompt, unlimited
     retries, no lockout (my call).
   - After one correct password, later `connect legacy01` connects with no prompt **for the rest
     of the game**, on any visit.
   - Password check trims spaces and ignores case (my call: a wrong-case typo must not feel like a bug).
   - The password is always typed, never offered by the notebook or by `help` (my call: finding
     it in Dan's mail and typing it is the "I'm in" beat).
   - `disconnect` (alias `exit`, `logout`) returns to the local prompt.
6. **Investigation commands on legacy01** for this pass, with placeholder output that matches the
   story: `uptime`, `ps aux` (aliases `ps`, `services`), `curl localhost:8080` (alias
   `test inventory-sync`), `ls` / `ls /opt/legacy`, `inspect 1042` (alias `ls -l /proc/1042/exe`).
   Real output text gets written during content work.
7. **Built-in commands:** `help` lists the notebook commands for the current host, then the line
   "Other commands may work if you know them." (my call: listing everything would spoil the
   investigation, spec §10). `clear` empties the transcript. `hostname` / `whoami` answer from the
   current host.
8. **Unknown input** → `Command not recognized. Type 'help' to see available commands.` Never silent.
9. **Matching is forgiving:** trim, lower-case, collapse repeated spaces, then exact match against
   the command or any alias for the current host.
10. **Story hooks:** a command row can reach an investigation tag when run (e.g.
    `Incident.Legacy01.ProcessesSeen`), and can have alternative output once a tag is reached.
    Connecting to legacy01 the first time reaches `Incident.Legacy01.Connected`. Nothing in this
    pass listens to these yet beyond tests.
11. **Persistence within a play session:** discovered commands, "new" flags and the legacy01
    unlock live in `UInvestigationStateSubsystem` (game-wide), so leaving and coming back to the
    console keeps them. The transcript itself resets when the player leaves the console (my call:
    a fresh `login:`-free boot banner each visit, still on the local prompt).

## 3. Non-goals (later passes)

- `reboot`, the failed restart and Game Over (spec §8 "Dangerous action").
- Migration commands, the replacement server, VLAN / network console.
- Autocomplete while typing, command history (up arrow), Guided/Expert modes, progressive hints.
- Writing the final command output text and the full Dan email thread (only the password mail
  below is needed now).
- Saving to disk across game launches (the project has no save system yet).
- Rewriting the `BasicCommands` wiki page. It currently mentions Tab autocomplete and `help` "on any
  machine", which this pass doesn't match; fix it in the next wiki content pass (my call: keeps this
  work off the uncommitted `DT_WikiPages` changes).

## 4. Anti-goals

- **Spoiling the investigation:** `help`, the notebook and error messages never list or suggest a
  command the player hasn't discovered (other than the basics).
- **Blocking players who know:** an undiscovered but valid command must still run when typed.
- **Dead input:** every Enter produces a visible response.
- **A notebook that feels like a cheat menu:** it only holds what the world taught.
- **Workstation leak:** no terminal app appears on any Binux station.

## 5. Constraints and current state

- UE 5.8, C++ module `arch_of_a_dead_ser`, Public/Private split, Automation tests in
  `Private/Tests` (see `WikiApplicationTests.cpp`, `MailApplicationTests.cpp` for the pattern).
  Blueprint/asset work goes through unreal-mcp; read memory note `unreal-mcp-graph-dsl-quirks`
  first. The editor must be closed for C++ builds on Mac.
- **Read state:** `UInvestigationStateSubsystem::MarkContentRead(Type, Id, ComputerId)` /
  `IsContentRead`. Wiki reads are recorded **globally** (invalid ComputerId). Mail reads are
  recorded **per computer** (e.g. Dan's mail read on `Computer.Dan`). Content types live in
  `ContentTypes.h` (`Mail`, `Wiki`, `App`).
- `FContentAvailability` (`ContentAvailability.h`) already expresses "visible from arrival tag X".
- The office stations are `BP_ComputerScreen` with `UOperatingSystemComponent` and `WBP_OSRoot`;
  their interaction (walk up, focus the screen, mouse/keyboard to UI, leave) is Blueprint.
  `BP_TerminalComputer` reuses that interaction and swaps the OS component and screen widget.
- Server names already exist in `DT_ServerStates` (monitoring): `legacy01`, `cache-01`, `cache-02`,
  `dns-01`, `dns-02`, ...
- No mail in `DT_Mails` contains a password yet.

## 6. Approaches considered

| Option | Trade-off | Decision |
|---|---|---|
| **C++ component + thin Blueprint** (`UTerminalOsComponent`, BP child `AC_TerminalOs`, data table, widget) | More files up front; matches Mail/Wiki/Monitoring, logic gets automation tests (important before `reboot` → Game Over exists) | **Chosen by user** |
| All Blueprint | Quicker to poke in editor; interpreter and rules untestable, hard to edit via MCP, breaks project pattern | Rejected |
| Reuse `UOperatingSystemComponent` with one full-screen terminal app | Least new plumbing; drags in windowing, desktop, login the terminal doesn't want; user asked for its own OS component | Rejected |

## 7. Design

### 7.1 Pieces
- **`UTerminalOsComponent`** (C++, `AC_TerminalOs` BP child placed on `BP_TerminalComputer`):
  owns the session (current host, waiting-for-password state, transcript lines), runs input, and
  exposes the notebook list. Broadcasts `OnTranscriptChanged`, `OnNotebookChanged`,
  `OnPromptChanged`. Configurable: `Commands` table, `Hosts` table, `LocalHostName`
  (default `srv-console`, my call), `UserName` (default `amino`).
- **Interpreter** (plain C++ class or static library, no UObject state) that, given normalized
  input + current host + investigation state, returns output lines and side effects (tags to
  reach, commands to reveal, host change). Kept separate from the component so tests drive it
  directly (spec §7: parsing separate from game state changes).
- **`DT_TerminalCommands`**, row struct `FTerminalCommand` (row name = CommandId):
  - `Host` (FName: `Local`, `legacy01`, or `Any`)
  - `Command` (canonical text, shown in the notebook), `Aliases` (array)
  - `Description` (FText, one line)
  - `Output` (FText, multiline), `AltOutput` + `AltOutputTag` (shown once the tag is reached)
  - `bAlwaysKnown`
  - `RevealedBy` (array of content keys `Mail/<Id>` or `Wiki/<Id>`)
  - `RevealsCommands` (array of CommandIds revealed when this one runs)
  - `ReachesTag` (optional investigation tag reached when run)
  - `SourceLabel` (FText shown as "from: ...", e.g. "Server Troubleshooting")
- **`DT_TerminalHosts`**, row struct `FTerminalHost` (row name = host name): `Access`
  (`Denied` / `Password`), `Password` (FString), `ArrivalTag` (optional; `Incident.Legacy01.Start`
  for legacy01; before it the host is "not found"), `Banner` (FText shown on connect),
  `UnlockTag` (tag reached on first success, `Incident.Legacy01.Connected`). Rows for legacy01
  plus the monitored servers (denied).
- **`WBP_TerminalScreen`** (UMG): black console, transcript scroll box (monospace), prompt line
  with an editable text that keeps keyboard focus, notebook panel on the right. Look: plain
  classic console, light grey on near-black, monospace, a single accent for "new" (my call; can be
  mocked on the design canvas before building if the user wants).

### 7.2 Discovery
- A command is **discovered** when `bAlwaysKnown`, or any `RevealedBy` key has been read **on any
  computer**, or it was revealed by another command's output, or the player ran it by typing.
- Needs one new subsystem query: `IsContentReadAnywhere(Type, Id)` (mail is per computer).
- Commands revealed by output or typed are recorded as content `Command/<CommandId>` read globally
  (new `ContentTypes::Command`). The "new" flag clears once the entry is run (clicked or typed);
  how that is stored is the builder's call (e.g. a `TerminalUsed/<Id>` content key).
- The notebook refreshes live on `OnContentReadNative` / `OnTagAddedNative`.

### 7.3 Session flow
Boot banner → local prompt `amino@srv-console:~$` → commands for host `Local` + `Any` →
`connect legacy01` → (password once) → prompt `legacy01$` → commands for `legacy01` + `Any` →
`disconnect` → local prompt. While waiting for a password, the notebook is disabled and input is
masked.

### 7.4 Content needed in this pass
- **Dan's old password email** in `DT_Mails`, on `Computer.Dan`, arriving with
  `Incident.Legacy01.Start` (placeholder text; final wording during content work). It reveals
  `connect legacy01`.
- `ServerTroubleshooting` wiki page reveals `uptime` and `ps aux`; `BasicCommands` covers the
  basics already.
- `ps aux` on legacy01 reveals `inspect 1042` and `curl localhost:8080`.
- Placeholder output for each legacy01 command consistent with spec §8 (inventory-sync PID 1042,
  executable `(deleted)`).

## 8. Testing
Automation tests (no world needed for the interpreter):
normalization and alias matching; host filtering; unknown command and unknown host messages;
denied host; legacy01 "not found" before its arrival tag and reachable after; password wrong / right / remembered after reconnect; masked password not added to
transcript; discovery from wiki, from mail read on another computer, from command output, from
typing; `help` lists only discovered commands; `AltOutput` after tag; `ReachesTag` fires.
Manual check in PIE: walk into the server room, use the console, click and type.

## 9. Left to the builder
Exact widget layout and sizes, scroll behaviour, banner text, typing-animation details, how the
"new" flag is stored, class/file names beyond those named here, and how `BP_TerminalComputer`
copies the station interaction (subclass vs duplicate of `BP_ComputerScreen`).
