# Feel and parity: a critique and a plan

2026-12-25, written against `dev` at `645901f` and [Obsidian 1.16](https://obsidian.md/changelog/2026-12-22-desktop-v1.16.2/) (22 December 2026). **No code was changed.** Nothing here replaces another plan until the owner says so.

| File | What it holds |
| --- | --- |
| [`CRITIQUE.md`](CRITIQUE.md) | What is good, what is wrong, and how each point was checked |
| [`PLAN.md`](PLAN.md) | What I would do, in order, with files, tests and a "done when" for each step |
| [`shots/`](shots) | Screenshots of the program that show the main problems |

## The verdict

Exhaust has **more features than it feels like it has**. The engine is good: it is fast, small, careful with typed text and well tested. What is behind Obsidian is the layer the hand and the eye meet. Four things cause most of that:

1. **The mouse, keyboard focus and clipboard misbehave in ordinary use.** A double-clicked word loses its selection if the hand moves one pixel. After a click on a ribbon button, typed text goes nowhere. On Linux (X11), pasting plain text can insert the previous rich paste again. The tests miss these because they click like a machine.
2. **Live preview and reading mode are two layout engines that disagree.** Live preview also puts everything on a grid of equal rows, so spacing can only be whole rows and the letters of a wrapped heading are cut.
3. **The shell looks like a tool under construction.** Boxed icons, purple frames around whole panels, no hover, no shadows, no transitions, and a developer hint always in the status bar. [`docs/GUI.md`](../GUI.md) listed 36 such points on 2026-12-06; the ones I re-checked are nearly all still there.
4. **62 of the 222 commands do nothing** when run, among them Ctrl+T, Ctrl+S, Ctrl+Shift+T and F1.

## The order I propose

| Phase | In one line |
| --- | --- |
| **1. Hands** | Every click, drag, key and paste does what the hand expects. Mostly small fixes with the largest effect. |
| **2. Page** | One layout for live preview and reading mode: real heights, the same spacing, nothing jumps. |
| **3. Shell** | Tabs, explorer, menus, settings and status bar made calm and finished. |
| **4. Features** | The missing features, reusing `PARITYPLAN1.md`, plus what Obsidian 1.13 to 1.16 added. |
| **5. Release** | Measure, package, sign off (the existing T5, I1 to I5, R4 and R5). |

Code clean-up runs inside each phase, only in the files that phase opens. The owner tries a build at the end of each phase, before the next one starts.

## Decisions for the owner

The plan assumes the recommendation until told otherwise.

1. **Do these phases go before what is left of `NEXT.md` (B1, B2, D1 to D12)?** Recommended: yes. More depth on top of the present feel will not be noticed.
2. **Where does a click on a link or a file open it?** Obsidian: the current tab, with Ctrl or middle click for a new one. [Your issue 4](https://github.com/Doggydoggywhatnow/exhaust/issues/4) asks for a new tab. Recommended: links as you asked; the explorer in the current tab; one setting for each.
3. **How do settings open?** Your reference screenshots show a panel over the window. Obsidian has used a separate window since 1.13, with a switch to turn it off. Recommended: the panel.
4. **Do the README's *(later)* items (URI, command line, web clipper, more importers, audio recorder, languages) go in 0.1.0?** Recommended: no, 0.2.0.
