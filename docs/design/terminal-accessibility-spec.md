# Archaeology of a Dead Server

## Terminal UX & Command Accessibility --- Game Design Specification

**Purpose:** Make terminal-based investigation accessible to players
with little or no technical background, without removing the feeling of
operating a real IT environment.

## 1. Design principle

The terminal is an investigation tool, not the puzzle itself.

The player should be challenged to understand **what is happening and
what information is needed**, not to memorize Linux syntax.

A player who has never used a terminal should be able to complete the
investigation. Experienced players should still be able to move faster
by recognizing commands and patterns.

Core principle:

> The player should discover *why* they need to run a command before the
> game teaches them *how* to run it.

## 2. Recommended interaction model

Use three complementary systems:

1.  **In-world documentation:** emails and wiki pages introduce commands
    in context.
2.  **Autocomplete and suggestions:** the terminal helps players find
    valid commands as they type.
3.  **Command Notebook:** discovered commands are saved in a reference
    panel and can be copied into the terminal.

These systems should work together. None should be the only way to
progress.

### 2.1 In-world documentation

Commands should appear in documents that explain the situation in plain
language.

Example wiki entry:

**Internal Wiki --- Server Troubleshooting**

When investigating an unresponsive server, check whether the machine is
running before attempting a restart.

  Task                           Command
  ------------------------------ -----------------------
  Check server uptime            `uptime`
  List running processes         `ps aux`
  Test the application locally   `curl localhost:8080`

The documentation should explain the purpose of each command, not just
provide syntax.

### 2.2 Autocomplete and command suggestions

The terminal should support:

-   Suggestions based on the text entered.
-   A short description for every suggestion.
-   Selection of a suggestion to execute it.
-   A `help` command listing available commands.
-   Clear feedback when a command is unknown.
-   Optional command history.

Suggestions should be contextual. Do not show every possible command
immediately if doing so would overwhelm the player.

Commands can become more prominent after the player discovers a relevant
wiki page, email, or technical clue.

### 2.3 Command Notebook

The player has a notebook accessible from the terminal or computer
interface.

It stores commands discovered through emails, wiki pages, and
investigations.

Each entry contains:

-   Command name and aliases.
-   Plain-language description.
-   Example usage.
-   Source where the player discovered it.
-   Optional indication of which systems it applies to.

Example:

  -----------------------------------------------------------------------
  Command                             Description
  ----------------------------------- -----------------------------------
  `uptime`                            Check how long a server has been
                                      running.

  `ps aux`                            Inspect running processes.

  `curl localhost:8080`               Test whether an application
                                      responds locally.
  -----------------------------------------------------------------------

The player can select a notebook entry to insert the command into the
terminal. The player should still choose to run it.

**Important:** Commands should remain usable even if the player has not
discovered their documentation. Experienced players must not be
artificially blocked from entering a command they already know.

## 3. Terminal interaction requirements

The terminal is a simulated interface. It does not execute real
operating-system commands.

It should provide:

-   A command input field.
-   A command output area.
-   A connection indicator and current host name.
-   Autocomplete suggestions.
-   A `help` command.
-   A command history.
-   A way to open the Command Notebook.
-   Clear success and error messages.

The terminal should preserve the visual language of a real shell while
remaining forgiving.

### Example interaction

``` text
legacy01 — Local Console
Connected.

$ help

Available commands:
  uptime
  ps aux
  curl localhost:8080
  inspect <process>
  ls <path>
  reboot

$ uptime

up 3652 days, 4 hours
```

The exact command set should be intentionally limited to what the game
needs.

## 4. Command design

Prefer commands that communicate intent clearly. Realistic Linux
commands can coexist with game-specific aliases.

  ------------------------------------------------------------------------
  Player intent           Accepted commands        Result
  ----------------------- ------------------------ -----------------------
  Check server uptime     `uptime`                 Displays server uptime.

  List processes          `ps`, `ps aux`,          Displays running
                          `services`               processes.

  Test the application    `curl localhost:8080`,   Displays the local HTTP
  locally                 `test inventory-sync`    response.

  Inspect files           `ls`, `ls /opt/legacy`   Displays files and
                                                   directories.

  Inspect a process       `inspect 1042`,          Displays executable
  executable              `ls -l /proc/1042/exe`   information.

  Restart the server      `reboot`                 Triggers the reboot
                                                   consequence.
  ------------------------------------------------------------------------

Game-specific aliases such as `services`, `test`, and `inspect` are
acceptable. They are convenience commands, not claims about standard
Linux utilities.

The command interpreter should accept common equivalent forms where
doing so does not create ambiguity.

## 5. Teaching without revealing the solution

The game should guide the player toward a useful investigation without
telling them exactly what conclusion to reach.

**Too explicit:**

> Run `ls -l /proc/1042/exe` to discover why legacy01 must not be
> rebooted.

This gives away the discovery.

**Better:**

> You found a running process, but its executable seems to be missing.
> The internal wiki might contain information about inspecting active
> processes.

This points the player toward a useful source without solving the
mystery.

### Progressive hint system

Use graduated hints:

1.  **Direction:** Suggest an area to investigate, such as the process
    list or server documentation.
2.  **Specificity:** Explain what kind of information the player should
    look for.
3.  **Command assistance:** Offer a relevant command or notebook entry
    if the player remains stuck.

Hints should be optional where possible. Avoid making the player wait
for a timer before receiving help.

## 6. Contextual command availability

Different computers and servers can expose different command sets.

For example:

-   A workstation may provide documentation, email, and monitoring
    tools.
-   `legacy01` may provide process inspection, local service tests, and
    file inspection.
-   A network console may provide switch and VLAN inspection commands.
-   The replacement server may provide deployment and health-check
    commands.

Do not expose commands that make no sense for the current machine.

The same command can return different results depending on the current
game state.

## 7. Unreal Engine implementation

Implement one reusable terminal system rather than building a separate
terminal for every machine.

Suggested components:

-   `WBP_Terminal`: terminal presentation and input.
-   `BP_Terminal`: terminal actor or interaction component.
-   `ST_TerminalCommand`: command definition.
-   `DT_TerminalCommands`: command data table.
-   `BP_CommandInterpreter`: resolves input and executes game actions.
-   `BP_CommandNotebook`: stores discovered command references.
-   `BP_IncidentManager`: owns incident state and consequences.

### 7.1 Command data structure

Suggested `ST_TerminalCommand` fields:

  -----------------------------------------------------------------------
  Field                               Purpose
  ----------------------------------- -----------------------------------
  `Command`                           Canonical command string.

  `Aliases`                           Accepted alternative inputs.

  `Description`                       Player-facing explanation.

  `Output`                            Static output, if applicable.

  `RequiredGameState`                 Optional condition for command
                                      behavior.

  `DiscoveryRequirement`              Optional document or clue
                                      associated with it.

  `ActionEvent`                       Gameplay action triggered by the
                                      command.

  `TargetSystem`                      System or host affected by the
                                      command.
  -----------------------------------------------------------------------

Use data-driven definitions wherever possible. Keep command parsing
separate from gameplay state changes.

### 7.2 Command execution flow

1.  Player submits text.
2.  Interpreter normalizes the input.
3.  Interpreter matches the command or alias.
4.  Interpreter checks the current host and relevant game state.
5.  The command returns output and/or triggers a gameplay event.
6.  The terminal displays the result.
7.  Any resulting incident-state changes are handled by the Incident
    Manager.

Unknown commands should return a useful message, such as:

``` text
Command not recognized.
Type 'help' to see available commands.
```

Do not silently ignore invalid input.

## 8. Important gameplay commands

### Investigation

``` text
uptime
ps aux
curl localhost:8080
ls /opt/legacy
inspect 1042
```

These commands help the player establish that:

-   `legacy01` is still running.
-   `inventory-sync` is an active process.
-   The application responds locally.
-   The original executable is missing from the filesystem.
-   The process references an executable marked `(deleted)`.

### Dangerous action

``` text
reboot
```

Before migration is complete, executing this command must:

1.  Stop the simulated server.
2.  Terminate the `inventory-sync` process.
3.  Attempt to start the service again.
4.  Fail because the required executable is missing.
5.  Trigger the production failure and Game Over sequence.

The game should make the consequence understandable through logs and
system feedback.

Do not add repeated confirmation dialogs that make the action impossible
to perform accidentally. The warning should primarily come from the
world: emails, wiki pages, labels, and the player's investigation.

### Scheduled maintenance reboot

A security patch reboots every Linux host at 10:00 in-world. `legacy01`
has no exception, so at 10:00 the patch agent runs the same sequence as
a manual `reboot` (steps 1 to 5 above). This is the investigation's
clock. Story context and emails: "The maintenance reboot" section of the
BCL IT Story Email Timeline.

**Discovery.** The first time the player connects to `legacy01`, the
console prints the pending reboot before the prompt:

``` text
legacy01 — Local Console
Connected.

Broadcast message from patch-agent@legacy01:
Scheduled maintenance (policy SEC-12): reboot at 10:00.
No exception on file for this host.

$
```

This reaches `Incident.Maintenance.NoticeSeen`.

**Commands on `legacy01`:**

  ------------------------------------------------------------------------
  Player intent           Accepted commands        Result
  ----------------------- ------------------------ -----------------------
  Check the time left     `date`, `time`           Current in-world time
                                                   and, once the notice is
                                                   seen, time until the
                                                   reboot.

  See the scheduled       `shutdown --show`,       Reboot time, owner
  reboot                  `maintenance`,           (`patch-agent`), policy
                          `schedule`               SEC-12, "no exception
                                                   on file".

  Cancel the reboot       `shutdown -c`,           "Shutdown cancelled."
                          `cancel reboot`          Then the revert below.

  Stop the patch agent    `systemctl stop          "Permission denied:
                          patch-agent`,            patch-agent is
                          `stop patch-agent`,      protected by policy
                          `kill <agent pid>`       SEC-12."
  ------------------------------------------------------------------------

**The false win.** `shutdown -c` really prints success. Five seconds
later, whatever the player is doing, the agent interrupts:

``` text
Shutdown cancelled.

$ ps aux

Broadcast message from patch-agent@legacy01:
Policy SEC-12 enforced. Host skipped its maintenance window.
Reboot rescheduled: 10:00.
```

This reaches `Incident.Maintenance.CancelReverted`. Further
`shutdown -c` attempts print the same revert immediately, without the
five-second gap. The patch agent appears in `ps aux` as `patch-agent`
once the notice is seen.

**Countdown broadcasts.** At 09:00, 09:30, 09:45, 09:55 and 09:59 the
connected console prints a broadcast, mid-input if necessary. Typed
text is kept and redrawn below the message. 09:00 also reaches
`Incident.Maintenance.T60` (the live Patch Manager reminder email).

``` text
Broadcast message from patch-agent@legacy01:
The system is going down for reboot in 15 minutes.
```

**At 10:00.**

-   Production traffic still on `legacy01` → the reboot sequence runs,
    the logs name `patch-agent` as the initiator, then Game Over.
-   Traffic already switched to the replacement server → the agent
    reboots `legacy01` anyway. `inventory-sync` dies and nothing breaks.
    This is a payoff beat: the server everyone was afraid to touch
    finally goes down, and it no longer matters.

There is no command that removes the deadline. The only defence is
finishing the migration. Do not hint this directly; the player learns
it from Jeremy's FAQ email ("hosts out of service are skipped").

**Clock.** `BP_IncidentManager` owns the in-world clock and the 10:00
deadline. It fires the countdown events, which the terminal shows as
broadcasts. The player gets 15 real minutes from
the start of the incident (`Incident.Legacy01.Start`) to the reboot, in
both Guided and Expert. Before that the clock runs at 15 real seconds
per in-world minute (10 in Expert) and waits at 09:45. When the incident
starts, the clock is re-paced so 10:00 falls exactly 15 minutes later.

**Implementation needs.** The terminal must accept asynchronous output
(broadcasts pushed by the Incident Manager), not only output returned
by a command. The OS needs a visible clock.

### Recovery and migration

The replacement server can expose a small set of simplified commands:

``` text
repository clone inventory-sync
configure inventory-sync
deploy inventory-sync
test inventory-sync
```

These are game-specific commands. They represent the migration workflow
without requiring real Git, shell, or deployment expertise.

The player must validate the replacement before switching traffic and
decommissioning `legacy01`.

## 9. Accessibility modes

Consider two optional assistance profiles.

### Guided

-   Autocomplete enabled.
-   Command descriptions visible.
-   Notebook prominently available.
-   Contextual hints available.
-   Common aliases accepted.

### Expert

-   Minimal suggestions.
-   More compact command descriptions.
-   Same command set and gameplay rules.
-   No artificial restrictions on commands the player already knows.

Both modes must preserve the same investigation and consequences. The
Expert mode should not unlock a different solution.

## 10. UX rules

-   Never require memorizing command syntax.
-   Never make exact punctuation the main challenge.
-   Prefer meaningful command names and aliases.
-   Explain technical output in readable language when appropriate.
-   Keep raw technical output available for players who want to inspect
    it.
-   Use documentation to teach commands in context.
-   Let experienced players type commands directly.
-   Do not reveal the answer through autocomplete or hints.
-   Keep dangerous actions possible, but make their consequences
    consistent.
-   Make the terminal responsive and readable; avoid long typing
    sequences that add no gameplay value.

## 11. Recommended development scope

Build the system incrementally.

### Milestone 1 --- Functional terminal

-   Input and output.
-   Command interpreter.
-   Small fixed command set.
-   Unknown-command feedback.
-   Host-specific command responses.

### Milestone 2 --- Accessibility

-   Autocomplete.
-   Command descriptions.
-   `help`.
-   Command history.
-   Command Notebook.

### Milestone 3 --- Narrative integration

-   Commands introduced by emails and wiki pages.
-   Contextual hints.
-   State-dependent command output.
-   Integration with the Incident Manager.

### Milestone 4 --- Consequences and migration

-   `reboot` and Game Over.
-   Scheduled maintenance reboot: in-world clock, countdown
    broadcasts, cancel-and-revert.
-   Network investigation commands.
-   VLAN correction.
-   Replacement-server deployment commands.
-   Health checks, traffic switch, and legacy decommissioning.

## 12. Final design direction

The terminal should feel authentic without demanding professional Linux
knowledge.

The player is not being tested on whether they remember `ps aux` or know
the `/proc` filesystem. They are being tested on whether they can
connect evidence, ask the right questions, and make safe decisions.

**The technical knowledge is the subject of the investigation, not a
barrier to playing it.**
