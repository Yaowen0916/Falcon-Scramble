# Planned shell

The shell is the player's window into the runtime: a launcher menu on
the outside, and an in-game menu on the inside. Every menu option must
have real content behind it — no placeholder entries.

## Launcher (outer shell)

- **Scramble!** first and preselected, then the five aircraft in one
  row of equal width: F-16A '87, F-16A A.T., F-16A Block 15,
  F/A-18 Hornet, MiG-29 Fulcrum.
- Cover/model linkage: an installed title is lit and selectable; a
  missing one shows as a grey silhouette in an empty slot and cannot be
  selected.
- **F1 helper**: drag in the player's own folder, zip, or several
  items at once. Recognised files import automatically — no extra Enter
  press, originals are never moved or deleted, and anything unsupported
  or version-mismatched is skipped with the reason written to a log.
- Players should never have to learn settings. Fixed folders, simple
  on/off or left/right choices, and sensible defaults come first;
  external `.ini` tuning exists for advanced adjustment only.

## In-game shell (inner shell)

An English in-game menu, opened without stealing keys the game itself
uses (the RetroX68K shell settled on Ctrl+Tab for exactly this reason;
that experience carries over here). The game pauses while the shell is
open, and changes preview live.

Four pages:

| Page       | Contents                                                        |
|------------|-----------------------------------------------------------------|
| `IMAGE`    | Display mode (original 4:3 / widened 16:9), CRT-light effect, scanlines, curvature, vignette, VSync. |
| `SOUND`    | Volume, mute, MIDI output device.                               |
| `CONTROL`  | Stick deadzone and sensitivity, axis trims, button mapping for the controls the game actually uses. |
| `LANGUAGE` | Falcon-only page: interface language and translation panel options. Other projects' shells keep only IMAGE / SOUND / CONTROL. |

Design notes carried over from the RetroX68K and AFWin shells:

- The generic shell is IMAGE / SOUND / CONTROL; LANGUAGE is exclusive
  to Falcon.
- Settings persist to an external `.ini` file next to the program.
- Coffee-black side bars (RGB 26, 17, 11) for the centred 4:3 mode.
- Original bitmap glyphs for in-game text; vector fonts clash with the
  original art. The default text style is the original look with a
  light CRT treatment.
- Aircraft vibration is part of the original flight feel and is never
  smoothed away.
- If anything is missing, the original presentation wins — the shell
  never fakes a feature that is not there.
