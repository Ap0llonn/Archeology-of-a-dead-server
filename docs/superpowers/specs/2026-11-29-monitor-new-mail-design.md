# Office monitor "new mail" screen — short design

## Why
The player should see from across the office which station has something new to read, without the
world monitors showing the full OS. The OS still appears only when the player sits at a station.

## Behaviour
- Each `BP_ComputerScreen` monitor (`Screen` static mesh) is dark/idle by default.
- When a mail becomes available for that station's `ComputerId` and is unread, the monitor shows a
  dedicated "new mail" image (emissive, slow pulse).
- Once every mail on that station is read, the monitor goes dark again.

## Approaches
- **Material swap on the `Screen` mesh (picked).** Cheapest to render, glows across a dim office,
  logic lives in C++ and is testable.
- World-space widget component: could show a count or sender, but costs more per station, small text
  reads badly at distance, more Blueprint wiring. Rejected.

## How
- C++ `UMailAttentionWatcher` (UObject): binds to a mail table, a ComputerId and
  `UInvestigationStateSubsystem`; listens to `OnTagAddedNative` and `OnContentReadNative`; exposes
  `HasUnreadMail()` and a native `OnChanged(bool)` fired only on unread/none transitions.
- `UOperatingSystemComponent` creates the watcher at BeginPlay (independent of whether the OS session
  runs), using the installed Mail app's `MailTable`; exposes BlueprintPure `HasUnreadMail()` and
  BlueprintAssignable `OnUnreadMailChanged(bool bHasUnreadMail)`.
- `BP_ComputerScreen`: at BeginPlay and on `OnUnreadMailChanged`, set the `Screen` mesh material to
  `MI_Screen_Off` or `MI_Screen_NewMail`. `BP_TerminalComputer` is untouched.
- Test: `ArchDeadServer.Mail.AttentionWatcher`.

## Notes from the build
- The VELTRON monitor's `VELTRON___dark_display_glass` slot only covers a rotated 0.25×0.25 UV patch
  (U 0.375–0.625 bottom→top, V 0–0.25 left→right). `M_Monitor_NewMail` remaps it with
  `UV = (V*4, 2.5 - U*4)` before sampling, so any 16:9 image fills the glass upright.
- Emissive strength defaults to 0.35 (pulsing 50–100%); 1.5 blew out under the office auto-exposure.
- Off state restores whatever material the glass had at BeginPlay, so other monitor meshes still work
  as long as they keep a slot with that name.

## Calls made by the builder
- Image is a generated envelope icon on a dark-blue BINUX-style background with a slow pulse; it can be
  replaced with a hand-made texture later by swapping the texture parameter.
- Mail already present at game start counts as new mail (the welcome email lights the player's station).
