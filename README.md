# SnakeTTY [WIP]

**Idea:**

- run the program in terminal with existing output lines.
- then spawn snake from current cursor with vim-like movement
- eat all characters of stdout to make snake's tail grow

**TODO:**

- move (resizable) ring buffer into `ring.{h,c}`
- move terminal functions into `hexes.h`
    - because it not `curses.h`
        - curses = plural of curse
        - hex = synonym of curse
        - hexes = plural of hex
    - curses = plural of curse = plural of (synonym of curse) = plural of hex = hexes
    - get it? `:^)`
