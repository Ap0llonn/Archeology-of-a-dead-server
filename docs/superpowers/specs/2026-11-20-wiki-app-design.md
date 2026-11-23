# Internal Wiki App and Shared Content Plumbing: Design

Date: 2026-11-20
Status: approaches approved, awaiting doc approval
Related: [Mail app design](2026-11-20-mail-app-design.md), [Terminal accessibility spec](../../design/terminal-accessibility-spec.md)

## 1. Intent

The Internal Wiki is the second documentation app on every workstation. In the terminal spec (§2.1), the wiki and mail are how the game teaches commands in context: a page like "Server Troubleshooting" explains *why* you'd check uptime or the process list before showing `uptime` and `ps aux`.

It should feel like a **real, neglected BCL Technologies wiki**: outdated "last updated" dates, authors who left long ago, dead links, a sidebar of categories nobody tidies. Some pages give hints toward commands.

**The user's priority is systems first, content later.** This work delivers a wiki that navigates, formats and tracks reading correctly, with a handful of placeholder pages to prove it. The real pages get written during game design.

## 2. Goals

1. A Wiki app on every workstation, launched from the desktop like Mail, in a draggable in-OS window.
2. **Company-wide content:** one shared DataTable of pages, visible on every computer by default, with optional per-computer restriction.
3. **Rich page bodies:** headings, paragraphs, command-styled text (`<cmd>`), muted notes, warnings, and **clickable links to other pages**, authored as lightweight markup in a single text field.
4. **Real-wiki navigation:** a Home page, a category sidebar listing pages, in-page links, Back, Home, and title/keyword search.
5. **Dead links:** a link to a page that doesn't exist, or isn't available yet, shows a "page not found" view instead of failing.
6. **Mid-investigation pages:** a page can carry an arrival Gameplay Tag and only appear once the tag is reached. If the wiki is open, it updates live.
7. **Reading is recorded globally** in the investigation state as content `Wiki/<PageId>`, so the future Command Notebook can unlock commands whose `DiscoveryRequirement` points at a wiki page.
8. **Shared plumbing (refactor):** a reusable visibility rule and a generalized "content type + ID" read state. Both Mail and the Wiki use them, and Mail is migrated in the same change.

## 3. Non-goals

- Writing the real wiki content (user writes it later). Only placeholder pages for testing ship here.
- Editing pages in game, page history and revisions, comments.
- Images, real tables or embedded media in page bodies. Command lists are written as styled lines, not grids.
- Full-text search of page bodies. Search covers title and keywords only.
- Unread or "new page" badges for the wiki.
- The Helpdesk app, the terminal, the Command Notebook and the Incident Manager.

## 4. Anti-goals

- **Silent dead ends:** a broken link must never do nothing; it shows the not-found page and Back still works.
- **Breaking Mail:** after the refactor, Mail must behave exactly as before (same inboxes, read state, badge, live arrival).
- **Markup that crashes or shows raw tags** for common mistakes (an unknown tag, an unclosed tag): it must degrade to readable text.
- **Two read-state systems:** Mail and the Wiki must record reading through the same subsystem API, so the Notebook has one place to listen.
- **Content-specific code in the shared layer:** the visibility rule and read state know nothing about mail or wiki fields.

## 5. Constraints and current state

- **Unreal Engine 5.8**, C++ module `arch_of_a_dead_ser`, existing Public/Private split, UE Automation tests under `Private/Tests`. Blueprint and asset work goes through unreal-mcp. Read the memory note `unreal-mcp-graph-dsl-quirks` first: never rewrite `BP_Player:EventGraph`, multi-output nodes need positional binds, `CreateEvent` delegate pins need manual wiring after `write_graph_dsl`, and the editor must be closed for C++ builds on Mac.
- **Today's Mail plumbing:**
  - `FMailEntry` has `ComputerIds` (FGameplayTagContainer; empty means a draft shown nowhere) and `ArrivalTag`.
  - `MailInbox::Build/BuildFor/CountUnread` filter by computer and arrival.
  - `UInvestigationStateSubsystem` has `MarkMailRead(ComputerId, MailId)`, `IsMailRead`, `OnMailRead` (plus native mirror), `AddTag`/`HasTag`/`GetTags`, `OnTagAdded`, and the `Investigation.AddTag` console command.
- **Blueprint users of the Mail read API:**
  - `WBP_OSRoot` binds `OnMailRead` → `HandleMailRead(ComputerId, MailId)` → `RefreshDesktop`, and unbinds on Destruct.
  - `UMailApplication` uses the native `OnMailReadNative`.
- **The app framework** (`UApplicationDefinition`, `UApplicationBase::GetOperatingSystem`, `UWindowManager` with frames in `WBP_OSRoot.WindowLayer`, desktop icons from `GetInstalledApplications`) needs no changes for a new app.
- **Placed computers:** 4 `BP_ComputerScreen` instances in `MainOffice` carry explicit `ApplicationDefinitions` overrides, so any new app must be added to the class default **and** to those 4 instances.
- **Unreal's `URichTextBlock`** renders markup via a `TextStyleSet` DataTable (`FRichTextStyleRow`) and `DecoratorClasses` (`URichTextBlockDecorator`). Clickable inline links need a custom decorator.

## 6. Approaches considered

### 6.1 Page body format
| Option | Trade-off | Decision |
|---|---|---|
| **Rich text markup in one field, rendered by `URichTextBlock` with a style table and a link decorator** | Writing content feels like lightweight markdown in the DataTable; styles are data; links need one C++ decorator | **Chosen** |
| Structured blocks (array of typed block structs) | Typed and tidy, but painful to edit as nested arrays in a DataTable, and each block type needs UI | Rejected |
| Plain text like Mail | Zero work, but no commands styling, links or headings, so it wouldn't feel like a wiki | Rejected |

### 6.2 Navigation
| Option | Trade-off | Decision |
|---|---|---|
| **Home page + category sidebar + in-page links + Back/Home + title/keyword search** | Feels like a real company wiki; each piece is cheap on top of the data; dead links come for free | **Chosen** |
| Flat list of all pages | Cheapest, but feels like a file list, not a wiki | Rejected |
| Links only | Cheap and atmospheric, but players can get lost with no index | Rejected |

### 6.3 Shared plumbing
Share the visibility rule and the read state; keep a **separate row struct, app class and widget per app**. A single catch-all "document" struct was rejected because mail, wiki and tickets have different fields, rules and UIs, and every row would carry half-empty fields.

## 7. Design

### 7.1 Shared visibility rule (new, C++)

```
UENUM(BlueprintType) enum class EContentScope : uint8 { AllComputers, ListedComputers };

USTRUCT(BlueprintType) struct FContentAvailability
  EContentScope Scope = ListedComputers;
  FGameplayTagContainer ComputerIds   (Categories="Computer"; used when Scope == ListedComputers)
  FGameplayTag ArrivalTag             (Categories="Incident"; empty = from the start)
  bool IsAvailable(const FGameplayTag& ComputerId, const FGameplayTagContainer& ReachedTags) const;
```

- `IsAvailable` is true when the arrival tag is empty or reached, **and**:
  - Scope is `AllComputers`, or
  - Scope is `ListedComputers` and `ComputerIds` has `ComputerId` exactly.
- With `ListedComputers`, an invalid ComputerId or an empty list is never available. That preserves Mail's "empty = draft" meaning.
- With `AllComputers`, an invalid ComputerId is still available, so the wiki works on a computer with no ID.
- Default Scope is `ListedComputers` (Mail's meaning). Wiki rows default to `AllComputers` through their struct's default member initializer.

### 7.2 Generalized read state (refactor of the subsystem)

Replace the mail-specific API with one content API.

- `bool MarkContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)`: true only on the first read for that key. An invalid ComputerId means global (not per computer).
- `bool IsContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId) const`
- `OnContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)`: dynamic multicast, plus native mirror `OnContentReadNative`. Fires only on the first read.
- Storage stays `UPROPERTY` containers keyed by computer tag (an empty tag is the global bucket), each holding a set of `"Type/Id"` FNames. A SaveGame can copy them later.
- Content type names are constants in one header: `ContentTypes::Mail = "Mail"`, `ContentTypes::Wiki = "Wiki"` (Helpdesk adds `"Ticket"` later).
- **Mail uses `ContentTypes::Mail` with its ComputerId** (per computer, as today). **The Wiki uses `ContentTypes::Wiki` with no ComputerId** (global).
- `MarkMailRead` / `IsMailRead` / `OnMailRead` / `OnMailReadNative` are **removed**. `MailInbox`, `UMailApplication` and `WBP_OSRoot` are updated to the content API. `WBP_OSRoot.HandleMailRead` becomes `HandleContentRead(ContentType, ContentId, ComputerId)` → `RefreshDesktop`.

### 7.3 Mail migration

- `FMailEntry` replaces its `ComputerIds` and `ArrivalTag` fields with `FContentAvailability Availability` (Scope `ListedComputers`).
- `MailInbox::Build` uses `Availability.IsAvailable`. Its behavior, tests and sort order are unchanged; the existing Mail tests are updated to the new field layout and must still pass.
- `DT_Mails` is re-saved with each row's `Availability` set to its current values: all `ListedComputers`, `[Computer.Dave]`, and `TestArrival` with `Incident.Debug.TestMail`. Verify all 4 rows afterwards.

### 7.4 Wiki data

`FWikiPage : FTableRowBase` (the row name is the **PageId**, for example `ServerTroubleshooting`):

| Field | Type | Notes |
|---|---|---|
| `Title` | FText | Shown in the header, the sidebar and search. |
| `Category` | FText | Sidebar grouping, for example "Infrastructure", "IT Procedures", "Archive". Empty means "Uncategorized". |
| `Author` | FText | For example "m.koval (inactive)". |
| `LastUpdated` | FText | Display only, for example "Last updated 8 years ago". |
| `SortOrder` | int32 | Order within a category (ascending); ties by Title. Also orders the categories (see §7.6). |
| `Keywords` | FText | Space- or comma-separated extra search terms. |
| `Body` | FText (multi-line) | Rich text markup (§7.5). |
| `Availability` | FContentAvailability | Default Scope `AllComputers`. |

- `DT_WikiPages` lives at `/Game/Features/Computers/DT_WikiPages`.
- The home page is the row named by `UWikiApplication::HomePageId` (default `Home`).

### 7.5 Body markup and rendering

`URichTextBlock` with `TextStyleSet = DT_WikiTextStyles` (`FRichTextStyleRow`). The supported tags:

| Markup | Meaning | Style |
|---|---|---|
| (untagged text) | Paragraph text | `Default`: Roboto Regular 14, text color |
| `<h1>…</>` | Page section heading | Bold 22, text color |
| `<h2>…</>` | Subheading | Bold 17, text color |
| `<cmd>…</>` | A command or path | Mono (engine `DroidSansMono` or `RobotoMono`), teal |
| `<muted>…</>` | Notes, outdated remarks | Regular 13, muted color |
| `<warn>…</>` | Warnings | Bold 14, warm red |
| `<link id="PageId">label</>` | Link to another page | Link decorator (below) |

**Link decorator:** a new C++ `UWikiLinkDecorator : URichTextBlockDecorator`.
- It renders a clickable, underlined label in the accent color.
- On click it calls `IWikiLinkHandler::HandleWikiLink(PageId)` on the first outer of the owning `URichTextBlock` that implements the interface. `IWikiLinkHandler` is a new UINTERFACE with a BlueprintNativeEvent `HandleWikiLink(FName PageId)`.
- A link whose target is missing or unavailable is rendered **the same** (players discover dead links by clicking) and leads to the not-found view.
- An unknown tag or a malformed link (no `id`) renders its label as plain text with no crash. `URichTextBlock`'s built-in behavior for unknown tags is acceptable if it shows readable text; verify it in a test or the playtest.

Command lists in the spec's table style are written as lines, for example `<cmd>uptime</>   Check server uptime`. Real tables are a non-goal.

### 7.6 Wiki logic (C++)

**Pure helper `WikiIndex`** (namespace, mirroring `MailInbox`, testable without a world):
- `TArray<FWikiPageListItem> ListPages(const UDataTable* Table, const FGameplayTag& ComputerId, const FGameplayTagContainer& ReachedTags, FName ExcludePageId = NAME_None)`: the sidebar list.
  - It contains every available page except `ExcludePageId`. The app passes `HomePageId`, because Home is reached by the Home button, not the sidebar.
  - **Category order (builder's call after review):** categories appear in order of the lowest `SortOrder` among their available pages, ties by category name. Pages with an empty Category form an "Uncategorized" group that always comes last. The content author controls the sidebar order with the one existing field; for example, give Archive pages high numbers to put Archive at the bottom.
  - Within a category, pages sort by SortOrder, then Title.
- `TArray<FWikiPageListItem> Search(… same inputs …, const FString& Query)`: available pages whose Title or Keywords contain every whitespace-separated query word, case-insensitively, sorted by Title. An empty or whitespace-only query returns an empty array.
- `bool FindAvailablePage(… same inputs …, FName PageId, FWikiPage& OutPage)`: false if the row is missing or unavailable.
- `FWikiPageListItem` holds {PageId, Title, Category}.

**`UWikiApplication : UApplicationBase`** (a Blueprint subclass `BP_WikiApp` sets the table):
- `TSoftObjectPtr<UDataTable> WikiTable`; `FName HomePageId = "Home"`.
- `GetPageList()`, `Search(Query)`: the `WikiIndex` calls with this OS's ComputerId and the subsystem's tags.
- `OpenPage(FName PageId)` sets `CurrentPageId`, pushes the previous current page onto a back stack, marks `Wiki/PageId` read globally if available, and broadcasts `OnPageChanged`. Opening the page already shown does nothing.
- `GoBack()` pops the stack (no-op when empty); `CanGoBack()`; `GoHome()` = `OpenPage(HomePageId)`.
- `GetCurrentPage(FWikiPage& Out)` returns false for a missing or unavailable page, which the UI shows as not-found.
- `GetCurrentPageId()`.
- Back stack: max 50 entries (oldest dropped).
- `Initialize` opens Home and binds the subsystem's native `OnTagAdded`. When a tag changes the set of available pages, it broadcasts `OnPageListChanged`, and also `OnPageChanged` if the current page's availability changed.
- `OnClosing` unbinds.
- Delegates: `OnPageChanged`, `OnPageListChanged` (dynamic, no params) plus native mirrors (same convention as Mail).
- Test seam: `InitializeForTest(UDataTable*, FGameplayTag ComputerId, UInvestigationStateSubsystem*)`.

### 7.7 Wiki UI

`WBP_WikiApp : UWikiAppWidgetBase`. `UWikiAppWidgetBase` is a new C++ base deriving `UApplicationWidgetBase` and implementing `IWikiLinkHandler`; it forwards `HandleWikiLink` to the bound `UWikiApplication::OpenPage`.

```
┌ Wiki ──────────────────────────────────────────────────────── X ┐
│ [‹ Back] [Home]   Internal Wiki            [ search…        ] │
│──────────────────┬──────────────────────────────────────────────│
│ INFRASTRUCTURE   │ Server Troubleshooting                       │
│  Legacy servers  │ IT Procedures · m.koval (inactive)           │
│  Network map     │ Last updated 8 years ago                     │
│ IT PROCEDURES    │──────────────────────────────────────────────│
│ ▸Server Trouble… │ When investigating an unresponsive server,   │
│  Onboarding      │ check whether the machine is running before  │
│ ARCHIVE          │ attempting a restart.                        │
│  Migration 2017  │ uptime     Check server uptime               │
│                  │ ps aux     List running processes            │
│                  │ See also: Legacy servers                     │
└──────────────────┴──────────────────────────────────────────────┘
```

- **Top bar:** Back (disabled when `!CanGoBack`), Home, title "Internal Wiki", and a search box. Typing filters live (or on Enter, builder's choice). A non-empty query replaces the main pane with results (title + category; click to open); clearing it returns to the current page.
- **Sidebar:** categories (uppercase, muted) with their pages. The current page is marked. Built from `GetPageList`, rebuilt on `OnPageListChanged`.
- **Main pane:** title, "Category · Author", the LastUpdated line, and the rich text body in a scroll box (scrolled to top on page change).
- **Not-found view:** "This page doesn't exist or has been moved." plus the requested PageId in muted text, and a Home link.

**Look (revised 2026-11-23).** The wiki is BCL's in-house web app, not an OS app, so only its browser chrome follows the Binux OS style. The page itself has its own MediaWiki-like look (see the "OS 2010" Claude design canvas, Wiki artboard):

- **Browser bar (OS style):** dark `#2d2d30` strip, Back and Home on the OS button textures, and a read-only address field (`T_OS_Field`) showing `http://wiki.bcl.local/index.php/<PageId>`, set in `RefreshPage`.
- **Page (BCL Wiki style):** light grey `#f6f6f6` background. Sidebar with a navy `#1b3a6b` "BCL" badge, "BCL Wiki / BCL Technologies", then the category list. An "Article" tab and the search box ("Search BCL Wiki") sit above a white article pane with a light blue `#a7d7f9` outline.
- **Article:** Roboto 26 title, grey `#a2a9b1` rule, "From BCL Wiki, the BCL Technologies internal wiki", the body, and a footer with "Category · Author" and the LastUpdated line.
- **Colors:** text `#202122`, muted `#54595d`, links `#0645ad` (sidebar items and `<link>` runs), current page in text color, hover `#eaecf0`.

### 7.8 App registration

- `DA_App_Wiki`: `AppId=Wiki`, `DisplayName="Wiki"`, `ApplicationClass=BP_WikiApp`, `WidgetClass=WBP_WikiApp`, size 980×640.
- Added after Mail in `ApplicationDefinitions` on the `BP_ComputerScreen` class default **and** the 4 placed instances in `MainOffice`.
- The desktop icon comes for free: a teal tile with "W", and no badge since the count is Mail-only.

### 7.9 Placeholder content (systems test only)

| PageId | Category | Purpose |
|---|---|---|
| `Home` | (none) | Welcome text, links to the pages below, plus a link to the missing `MigrationPlan2017` |
| `ServerTroubleshooting` | IT Procedures | Uses `h1`, `cmd`, `muted`, `warn` and a link to `LegacyServers` |
| `LegacyServers` | Infrastructure | `ArrivalTag = Incident.Debug.TestWiki` (new tag): proves live arrival, and that the link from ServerTroubleshooting is a dead link until then |
| `Onboarding` | IT Procedures | Keywords test (`badge laptop vpn`) |
| `RestrictedNotes` | Archive | `Scope = ListedComputers`, `[Computer.Dave]`: proves per-computer restriction |

The new tag `Incident.Debug.TestWiki` goes in `Config/DefaultGameplayTags.ini`.

## 8. Edge cases

- **Wiki opened on a computer without a ComputerId:** all `AllComputers` pages work, and `ListedComputers` pages are hidden.
- **Link to the current page:** no history entry, nothing happens.
- **A page arrives while the player is on its not-found view:** the view switches to the page live, and `Wiki/<PageId>` is recorded as read at that moment (builder's call after review).
- **The current page becomes unavailable:** not possible today, since tags are only ever added. The design handles it by showing not-found on the next `OnPageChanged`.
- **Esc with the wiki open:** the window and app survive (window host behavior), and the current page and back stack are kept.
- **Logging out closes the app:** reading history persists in the subsystem; navigation history doesn't, which is fine.
- **`HomePageId` missing from the table:** the app opens on the not-found view.

## 9. Verification

- **Automation tests (C++):**
  - `FContentAvailability`: both scopes, an invalid computer, arrival gating, and an empty list as a draft.
  - Content read state: per computer vs global, first-read-only events, independent content types.
  - Mail regression: all existing Mail tests, updated to `Availability`, must still pass.
  - `WikiIndex`: list order, category order by lowest SortOrder with Uncategorized last, Home excluded, search (multi-word, case, keywords, empty query), FindAvailablePage (missing, gated, restricted).
  - `UWikiApplication`: open, back, home, back-stack cap, no-op re-open, read recorded as `Wiki/<Id>` globally, live arrival broadcasts.
  - Link decorator: parsing `id` from a `<link>` tag and forwarding to an `IWikiLinkHandler`, testable via a small seam.
- **Playtest checklist:**
  1. The Wiki icon shows on every computer and opens Home inside the OS screen.
  2. Click a link, then Back, then Home.
  3. The `LegacyServers` link shows not-found. Run `Investigation.AddTag Incident.Debug.TestWiki`, and the sidebar and link work live.
  4. Search "badge" finds Onboarding.
  5. `RestrictedNotes` shows on Dave's computer only.
  6. Mail still works exactly as before (badge, read, live arrival).
  7. Styled text renders: headings, teal monospace commands, muted and warning lines.

## 10. Left to the builder

- Exact widget hierarchy, spacing and fonts within the palette; the mono font choice.
- Whether search filters live or on Enter.
- File layout within Public/Private; names of helper structs not listed here.
- How the decorator's clickable label is built in Slate (for example `SRichTextHyperlink` or a styled `SButton`), as long as it works under UI-only input and matches the palette.
