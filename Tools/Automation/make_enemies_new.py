"""Writes Tools/Automation/enemies_new.txt (repeated teleports are easier to generate than to type).

    python Tools/Automation/make_enemies_new.py [hill spiker x]
"""
import sys

spiker_x = sys.argv[1] if len(sys.argv) > 1 else "1762"
L = '''# The game's own enemies in level 2 (Hopper, Spiker, Buzzer): their behaviour and their contact
# with the player. Enemies tick only near the view, so the player is moved next to each one. The
# player is made big (setlevel 2, then a wait: growing freezes them) before each hit, so a hit
# shrinks instead of killing.
wait 60
hold W 2            # title -> world map
wait 90
hold RIGHT 2
wait 20
hold UP 2
wait 20
hold RIGHT 2
wait 20
hold RIGHT 2
wait 20
hold S 2            # enter level 2
wait 2
setlevel 2
wait 70
teleport 470 352 0 0        # below the plateau: its spiker turns at the pipe and at the edge
wait 300
state spiker_patrol
shot ../Saved/Automation/enemies_new/01_spiker.png
wait 2
teleport 1488 300 0 0.2     # onto the first hopper
wait 40
state hopper_stomped'''.split('\n')
for i in range(40):           # drop onto the buzzer between the pillars until it is hit
    L += ['teleport 2344 226 0 0.15', 'wait 6']
L += ['teleport 2450 352 0 0    # back on the ground before falling into the gap', 'wait 2',
      'state buzzer_drop', 'setlevel 2', 'wait 70',
      'teleport 2850 352 0 0       # right of the second hopper (the koopa walks away left): it hops to the player',
      'wait 260', 'state hopper_hit', 'shot ../Saved/Automation/enemies_new/02_hopper.png', 'wait 2',
      'setlevel 2', 'wait 70',
      'teleport %s 240 0 0.2     # onto the spiker on the hill: its spikes hurt' % spiker_x,
      'wait 60', 'state spiker_spikes', 'setlevel 2', 'wait 70']
for i in range(55):           # hover on the first buzzer's line until it flies into the player
    L += ['teleport 1064 208 0 0', 'wait 3']
L += ['state buzzer_hover', 'shot ../Saved/Automation/enemies_new/03_buzzer.png', 'wait 2',
      'setlevel 3', 'wait 60',
      'teleport 610 300 0 0        # tail form on the plateau: swing at its spiker (only the tail or a shell beat it)',
      'wait 20']
for i in range(8):
    L += ['hold A 3', 'wait 20']
L += ['state spiker_tail', 'shot ../Saved/Automation/enemies_new/04_spiker_tail.png', 'wait 2',
      'expect_coverage Spiker.Wall Spiker.Edge Mario.Hopper.Stomp Hopper.Hop Hopper.Land Mario.Hopper.Damage '
      'Mario.Spiker.Spikes Mario.Buzzer.Stomp Mario.Buzzer.Damage HitBox.Spiker',
      'quit']
open('Tools/Automation/enemies_new.txt', 'w', newline='\r\n').write('\n'.join(L) + '\n')
