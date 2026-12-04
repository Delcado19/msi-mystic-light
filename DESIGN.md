---
name: Lighting Studio
description: Dark, precise control desk for RGB lighting; the hardware's light is the colour, the chrome stays ice-cold and quiet.
colors:
  surround: "#06101E"
  chrome: "#091526"
  panel: "#0D1D30"
  input: "#071321"
  section: "#122A40"
  hover: "#19344B"
  selected: "#123D52"
  separator: "#294358"
  border: "#567A91"
  text: "#EAF7FF"
  secondary: "#AEC6D6"
  accent: "#45DDF5"
  state-running: "#7DE8C3"
  state-error: "#FF9EAC"
  disabled: "#5F7687"
  danger: "#FF7A85"
  dot-active: "#3FB950"
  dot-idle: "#8B949E"
  dot-error: "#F85149"
  preview-play: "#57E389"
  preview-stop: "#FF5C68"
  canvas-tag: "#1A2130"
typography:
  headline:
    fontFamily: "Segoe UI, system-ui, sans-serif"
    fontSize: "16px"
    fontWeight: 600
  title:
    fontFamily: "Segoe UI, system-ui, sans-serif"
    fontSize: "10pt"
    fontWeight: 600
  body:
    fontFamily: "Segoe UI, system-ui, sans-serif"
    fontSize: "10pt"
    fontWeight: 400
  label:
    fontFamily: "Segoe UI, system-ui, sans-serif"
    fontSize: "9pt"
    fontWeight: 600
rounded:
  item: "2px"
  check: "3px"
  control: "4px"
  card: "6px"
spacing:
  xs: "4px"
  sm: "6px"
  md: "8px"
  lg: "10px"
  xl: "24px"
components:
  button:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.text}"
    rounded: "{rounded.control}"
    padding: "4px 8px"
  button-hover:
    backgroundColor: "{colors.hover}"
  button-checked:
    backgroundColor: "{colors.selected}"
  button-primary:
    backgroundColor: "{colors.selected}"
    textColor: "{colors.text}"
    typography: "{typography.title}"
    rounded: "{rounded.control}"
    padding: "4px 8px"
  input:
    backgroundColor: "{colors.input}"
    textColor: "{colors.text}"
    rounded: "{rounded.control}"
    padding: "3px 4px"
  tab:
    backgroundColor: "{colors.chrome}"
    textColor: "{colors.secondary}"
    padding: "5px 10px"
  tab-selected:
    backgroundColor: "{colors.selected}"
    textColor: "{colors.accent}"
  list-item-selected:
    backgroundColor: "{colors.selected}"
    textColor: "{colors.text}"
    rounded: "{rounded.item}"
    padding: "5px 4px"
  status-badge:
    backgroundColor: "{colors.chrome}"
    textColor: "{colors.text}"
    rounded: "{rounded.control}"
    padding: "4px 10px"
  empty-state:
    backgroundColor: "{colors.chrome}"
    rounded: "{rounded.card}"
    padding: "24px"
---

# Design System: Lighting Studio

Recorded 2026-11-17, restored from commit 2cc8393 and updated 2026-11-30 for the colors, tab order and canvas. The other sections were not re-checked against the code.

## Overview

**Creative North Star: "Control Desk in the Ice"**

Lighting Studio is a cool, precise control desk set into a polar night. The chrome is a family of deep blue-blacks that recede behind the work; the only saturated colour in the interface is a single ice-cyan that marks what is selected, focused or active. Everything else that glows belongs to the user's hardware and effects on the canvas, never to the chrome.

The window sits on a cropped aurora/ice landscape (`assets/branding/lighting-studio-background.png`) under a dark veil, and every panel is a translucent dark layer over that scenery. Density is that of a desktop production tool: compact rows, small labels, many controls visible at once. The intended feel is technical and edged, like a hardware control panel: clear structure, visible boundaries, nothing soft or decorative. Today's implementation is flat with small radii, which is the base that direction builds on.

Confirmed rejections: no light theme, and no vendor look (it must not resemble MSI Center, Razer Synapse or SignalRGB).

**Key Characteristics:**
- Deep blue-black chrome in tight tonal steps; panels translucent over the aurora scenery.
- One accent, ice-cyan, reserved for selection, focus, progress and the active tab.
- Flat surfaces, 1px borders, small radii; depth from tone and translucency, not shadows.
- Compact, information-dense operate-mode layout.
- Colour on screen is the user's lighting; the chrome stays monochrome.

## Colors

A narrow band of blue-black neutrals with one ice-cyan voice and two quiet state colours.

### Primary
- **Ice Cyan** (accent): selected tab text and underline, focus borders, checked boxes and radios, slider fill, the left marker of selected list rows, primary-button border.

### Neutral
- **Polar Night** (surround): window and dialog base behind the scenery.
- **Desk Chrome** (chrome): toolbars, dock titles, tabs, trees and lists, status badges.
- **Panel Slate** (panel): buttons, menus, header sections, scroll tracks, unchecked indicators.
- **Well Black** (input): text fields, combo boxes and spin boxes; darker than the panel so entry wells read as recessed.
- **Section Navy** (section): grouped sections inside panels.
- **Hover Steel** (hover): hover fill for buttons, menu items and tabs; tooltip background.
- **Selected Deep Teal** (selected): checked/pressed buttons, selected tabs and rows, primary buttons.
- **Rule Line** (separator): splitters, toolbar and menu separators, slider grooves, disabled borders.
- **Frost Edge** (border): default 1px border of controls, focus-neutral outline.
- **Frost White** (text): primary text, slider handle.
- **Mist** (secondary): dock titles, unselected tabs, muted labels, headers, scroll handles.
- **Dimmed Steel** (disabled): disabled text and controls, clearly dimmer than Mist (owner review 2026-11-26).
- **Warning Coral** (danger): destructive buttons only (Remove, Clear all LEDs).
- **Status dots** (dot-active, dot-idle, dot-error): active, idle and error counts in the status pill only. The pill turns red only with errors; devices that are not connected are counted in words.
- **Preview Play / Stop** (preview-play, preview-stop): the two icons of the preview button only.
- **Canvas Tag** (canvas-tag): header tabs and shared-color chips on the Layout canvas.
- **Running Mint** (state-running) and **Fault Rose** (state-error): text and border of output status badges only.

Translucent layers used directly in the stylesheet: inspector/navigator surfaces and header buttons `rgba(9, 22, 37, 180)`, menu bar/toolbar/status bar `rgba(9, 22, 37, 215)`, background veil `rgba(4, 12, 22, 60)`.

### Named Rules
**The One Ice Rule.** Ice Cyan is the only accent. It marks state (selected, focused, active, checked), never decoration. Documented exceptions: destructive buttons, the status dots and the preview play/stop icons.
**The Light Belongs to the Hardware Rule.** Saturated colour in the window comes from the canvas and the user's effects; the chrome adds none of its own. Documented exception (owner, 2026-12-04): the colour swatch on the recording pages of the missing-hardware assistant shows the requested colour as content; every control around it keeps this scheme.

## Typography

**Display Font:** none (the branding banner carries the wordmark as an image)
**Body Font:** Segoe UI, the Windows system font (Qt default), never below 10pt
**Label/Mono Font:** same family; no monospace in the chrome

**Character:** System type, kept small and dense; hierarchy comes from weight (400/600) and colour (Frost White vs Mist), not from size jumps.

### Hierarchy
- **Headline** (600, 16px): panel headings (`heading` labels).
- **Title** (600, 10pt): dock titles, project name, primary buttons, active navigation.
- **Body** (400, 10pt): all controls, lists and values.
- **Label** (600, 9pt): editor-target and mode badges, disclosure section headers.

### Named Rules
**The Weight-Not-Size Rule.** Emphasis is 600 weight or Frost White on Mist, not larger type.

## Layout

A desktop main window: menu bar and branded header row on top, then workspace tabs (Devices, Layout, Effects). Editing tabs use a left navigator dock and a right inspector dock around a central canvas; Devices is a two-column operate view. Below 1180px window width the inspector collapses once (compact workspace). Spacing runs on small steps: 4px and 6px inside controls, 8-10px around toolbars and lists, 24px only for empty states.

## Elevation & Depth

Flat. No drop shadows anywhere. Depth comes from tone steps (Polar Night → Desk Chrome → Panel Slate → Hover Steel) and from translucent dark panels over the background scenery.

### Named Rules
**The No-Shadow Rule.** Separation is a tone step, a 1px Rule Line or translucency, never a shadow or glow.

## Shapes

Small, near-square radii: 2px on list rows, 3px on checkboxes, 4px on buttons, inputs, tabs and badges, 6px only on empty-state cards; radio indicators are round. 1px borders on every interactive control; 2px bottom border marks the selected workspace tab; a 2px left border marks a selected list row. Toolbars and docks are square-edged and divided by 1px Rule Lines.

## Components

### Buttons
- **Shape:** gently squared (4px), 1px Frost Edge border.
- **Default:** Panel Slate fill, Frost White text, 4px 8px padding.
- **Hover / Focus:** Hover Steel fill; focus turns the border Ice Cyan.
- **Checked / Pressed:** Selected Deep Teal fill with Ice Cyan border.
- **Primary:** Selected Deep Teal fill, Ice Cyan border, 600 weight.
- **Disabled:** Dimmed Steel text on Panel Slate with Rule Line border.

### Cards / Containers
- **Corner Style:** square docks and toolbars; 6px only for empty-state cards.
- **Background:** translucent `rgba(9, 22, 37, 180)` for navigator and inspector surfaces; Desk Chrome for lists and badges.
- **Shadow Strategy:** none (see Elevation & Depth).
- **Border:** 1px Rule Line between regions; 1px Frost Edge on empty-state cards.

### Inputs / Fields
- **Style:** Well Black fill, 1px Frost Edge border, 4px radius, 3px 4px padding; spin-box arrows hidden.
- **Focus:** border turns Ice Cyan.

### Navigation
- **Workspace tabs:** Desk Chrome tabs with Mist text; selected tab gets Ice Cyan text, a 2px Ice Cyan bottom rule and Selected Deep Teal fill.
- **Editor target tabs:** bordered 4px pills (min 82px wide); selected uses Selected Deep Teal with Ice Cyan border.
- **Lists and trees:** 5px 4px rows; selected row gets Selected Deep Teal fill and a 2px Ice Cyan left marker.

### Status Badges (signature)
Output state in the status bar: 4px 10px, 1px border, 4px radius on Desk Chrome. Running uses Running Mint for text and border, error/faulted uses Fault Rose; all other states stay Frost Edge.

### Layout canvas selection (2026-11-30)
A white line on a dark outline, 6 screen pixels around the housing, turning with the part; white square corner grips, a round rotation grip. Tags and chips keep their screen size. Photos and drawings are shown at 40 % brightness and one fifth of their saturation, so the sampled LEDs stay the brightest thing on the canvas.

## Do's and Don'ts

### Do:
- **Do** keep the chrome in the blue-black neutrals and use Ice Cyan (#45DDF5) only for state.
- **Do** separate regions with a tone step or a 1px Rule Line (#294358).
- **Do** keep panels translucent over the aurora scenery so the window reads as one place.
- **Do** add new colours through `studioThemeColors` in `src/editor/StudioTheme.h` and reference them as `@role` in the stylesheet.

### Don't:
- **Don't** introduce a light theme or light surfaces.
- **Don't** imitate MSI Center, Razer Synapse or SignalRGB.
- **Don't** add shadows or glows to chrome elements.
- **Don't** add a second accent colour; state colours stay limited to the exceptions named above.
