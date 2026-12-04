# UI polish (0.12.0)

The 0.12.0 update revisits the shared stylesheet that every panel inherits. The
goal was not a new look — the Void Black design system and its glass surfaces
stay as they are — but a consistent one: the same corner radius, the same hover
language, the same hairline edges and the same focus treatment from the menu bar
down to the smallest status-bar label.

Every entry below is a real rule in `ThemeManager::styleSheet()`, keyed by the
number in the comment above it. Because the sheet is generated from the active
theme's roles, built-in and user themes all pick the changes up without edits.

## Surfaces

| # | Change |
|---|--------|
| 01 | Application surface stays flat; panels keep their own translucent colour. |
| 02 | Main-window separators are 1 px hairlines instead of raised grooves. |

## Menus and tooltips

| # | Change |
|---|--------|
| 03 | The menu bar sits on a bottom hairline with real padding. |
| 04 | Menu-bar items use a rounded pill hover that matches buttons. |
| 05 | Disabled menu-bar entries dim to the gutter colour. |
| 06 | Menus are glass panels with one hairline border and inner padding. |
| 07 | Menu items reserve an icon column and a comfortable click target. |
| 08 | Selection uses the shared accent wash rather than the platform highlight. |
| 09 | Disabled actions use the same dim colour as disabled inputs. |
| 10 | Separators are short lines inset by 8 px. |
| 11 | Checkable menu entries keep a fixed indicator gutter. |
| 12 | Tooltips get the inspector card treatment: radius, border, padding. |

## Activity rail

| # | Change |
|---|--------|
| 13 | The rail has its own tinted surface and a hairline right edge. |
| 14 | Icons are borderless until hovered. |
| 15 | Hover is a soft wash, not a full button. |
| 16 | The checked activity keeps its accent rail and accent icon. |
| 17 | Keyboard focus is a visible accent ring (new arrow-key navigation). |
| 18 | Pressed is denser than hover. |
| 19 | Disabled activities recede. |

## Sidebar

| # | Change |
|---|--------|
| 20 | Sidebar surface and right edge are theme-driven. |
| 21 | Section headers use semibold weight and tight tracking. |
| 22 | Header rows that carry buttons stay transparent. |
| 23 | Hints get consistent inset padding. |

## Item views

| # | Change |
|---|--------|
| 24 | Trees, lists and tables share one rounded, inset surface. |
| 25 | Rows have padding and a matching corner radius. |
| 26 | Hover previews the row under the pointer. |
| 27 | Selection stays visible but dimmer when the view loses focus. |
| 28 | Header sections read as labels: no borders, semibold, 6 px padding. |
| 29 | Sortable headers show hover and press feedback. |
| 30 | Table grid lines and the corner button use hairline/header tokens. |
| 31 | Native focus rectangles are replaced by the themed borders. |

## Tabs

| # | Change |
|---|--------|
| 32 | The tab pane is a rounded card that meets the selected tab. |
| 33 | Tabs are pills with even padding. |
| 34 | The selected tab is raised and carries an accent rail. |
| 35 | Tab hover matches list-row hover. |
| 36 | Tab close buttons get their own hover background. |
| 37 | Disabled tabs dim. |

## Editor chrome

| # | Change |
|---|--------|
| 38 | The file header is a header bar with a bottom hairline. |
| 39 | The path is secondary text; the muted variant is dimmer still. |
| 40 | Test and hex output use a monospaced stack so columns line up. |

## Inputs

| # | Change |
|---|--------|
| 41 | All text inputs share one radius, padding, border and selection colour. |
| 42 | Focus is a single accent hairline on every input type. |
| 43 | Disabled inputs keep their shape at lower contrast. |
| 44 | Read-only line edits are visually distinct from editable ones. |
| 45 | Combo popups match menus, with padded items. |
| 46 | Spin-box arrows have a hover target instead of a native sliver. |

## Buttons

| # | Change |
|---|--------|
| 47 | One button shape everywhere. |
| 48 | Hover raises the border to the focus colour. |
| 49 | Pressed uses the accent wash. |
| 50 | The default action is filled with the accent. |
| 51 | Disabled buttons dim without losing their outline. |
| 52 | Tool buttons share the hover/press language. |
| 53 | Check and radio rows are clickable across their label, with sized indicators. |
| 54 | Sliders share the accent and the input groove, with a hover ring. |

## Docks, groups, splitters

| # | Change |
|---|--------|
| 55 | Dock titles are rounded header cards. |
| 56 | Dock close and float buttons stay subtle until hovered. |
| 57 | Group titles are placed on the border in the panel text colour. |
| 58 | Splitter handles glow on hover so they are easier to grab. |

## Scrollbars

| # | Change |
|---|--------|
| 59 | Thin overlay scrollbars that do not steal content width. |
| 60 | Rounded handles with a minimum grab size. |
| 61 | Hover and drag are distinguishable (focus colour, then accent). |
| 62 | No arrow buttons at either end. |
| 63 | The scroll-area corner stays empty. |

## Status bar and progress

| # | Change |
|---|--------|
| 64 | The status bar keeps its own surface, text role and top hairline. |
| 65 | Status entries have consistent horizontal padding. |
| 66 | No raised item borders inside the status bar. |
| 67 | Progress bars are slim rounded capsules with a minimum height. |
| 68 | The chunk carries a subtle accent gradient. |

## Dialogs and shared components

| # | Change |
|---|--------|
| 69 | Dialogs use the window surface, not the panel wash. |
| 70 | Dialog buttons have a consistent minimum width. |
| 71 | The command palette list is a card with padded items. |
| 72 | Section labels are quiet semibold captions. |
| 73 | Hints use the panel text colour. |
| 74 | Disabled hints recede without disappearing. |
| 75 | Empty states are typographic: a 15 px semibold title over muted body text. |

## Outside the stylesheet

Three UI behaviours changed in code:

- The activity rail is focusable and moves with Up/Down, Home and End
  (`ActivityBar::eventFilter`), and every button reports an accessible name and
  description.
- Activity buttons use a pointing-hand cursor and keep their icon kind, so
  `setIconColor()` recolours all of them — previously only seven hard-coded ids
  were known and the rest kept a stale colour.
- Tooltips on the rail state what each activity opens.

## Interaction states

Hover, keyboard focus and press were captured from the running application with
the second rail item (Navigator) in each state, so entries 15, 17 and 18 are
documented rather than only described.

| Hover (15) | Focus (17) | Pressed (18) |
|---|---|---|
| ![Soft hover wash on the Navigator activity](screenshots/ui-0.12-rail-hover-zoom.png) | ![Accent focus ring on the Navigator activity](screenshots/ui-0.12-rail-focus-zoom.png) | ![Denser accent wash while pressed](screenshots/ui-0.12-rail-pressed-zoom.png) |

Each capture is the left 300x232 px of a 1280x720 window, cropped to the rail
and the explorer header and scaled 3x with nearest-neighbour so the 1 px focus
edge stays legible. The uncropped frames are
`screenshots/ui-0.12-rail-{hover,focus,pressed}.png`.

## Verification

- `scripts/build.sh` builds cleanly with the project warning set.
- The full suite passes: **182/182**, including two new tests
  (`ThemeTest.IdCannotEscapeTheUserThemeDirectory` and
  `ActivityBarTest.ArrowKeysMoveFocusAndThemeRecolourCoversEveryItem`).
- Screenshots were rendered from the running application at 1280x720:
  `docs/screenshots/ui-0.12-explorer.png` and
  `docs/screenshots/ui-0.12-navigator.png`. They were inspected for layout,
  contrast and clipping; the Welcome page, editor, output panel and Navigator
  render with the new rules.
- The navigator capture also shows the Welcome page at 0.12.0, which confirms the
  version bump reached the running binary.
- Hover, focus and pressed were captured with
  `--screenshot-state hover|focus|pressed`, which puts the second activity-rail
  item into that state before `grab()`. The offscreen platform delivers no
  pointer or keyboard input, so the state is synthesised explicitly instead of
  relying on a delay; the three frames differ exactly where the sheet says they
  should (hover wash, 1 px focus edge, accent wash while pressed).

Not verified here: a Windows build of this update, and states that need a live
pointer path beyond the rail (dragging a slider, scrollbar hover, dragging a
splitter). Those use the same shared rules, but they were not photographed.
