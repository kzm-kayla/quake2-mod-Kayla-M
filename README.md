# Time-Shift Arena Overhaul (Quake 2 Mod)

## Setup & Launch
1. Place `gamex86.dll` inside `Quake 2/Chaos/`.
2. In Steam, open **Quake II > Properties > Launch Options** and enter:
   `+set game Chaos +map q2dm1`
3. Click **Play** and choose **Play Quake II (Original)** (or open the in-game console `~` and type `game Chaos` followed by `map q2dm1`).

## Controls
- **B**: Toggle Bullet Time (Slow-Motion)
- **F1**: Open Custom Help Screen
- **Space (x2 in mid-air)**: Double Jump Perk (Wave 2+)

## Deliverables Implemented
- **Max-Payne-Style Weapons**: Ricocheting Blaster spread, 8-bolt Laser Shotgun, Dual Akimbo Machinegun tracers, Dual Mega-Rockets, and Soft Aim-Assist.
- **Bullet Time (Slow-Mo)**: Toggleable slow-motion with a recharging 0-200% energy meter that slows enemies and projectiles while the player moves at normal speed.
- **Arena Wave System**: Escalating waves of Strogg enemies on `q2dm1` with permadeath reset back to Wave 1 and partial health restoration between waves.
- **One Gun Per Wave**: Floor pickups removed; player inventory locks to one infinite-ammo weapon per wave.
- **5 Stacking Wave Perks**: +70% Speed & Double Jump (Wave 2), 200% Max Bullet Time (Wave 3), 2x Energy Recharge (Wave 4), 2x Weapon Damage (Wave 5), and +25 HP Vampiric Kill Heal (Wave 6+).
- **Custom UI & HUD**: Custom `F1` Help Screen (`HelpComputer`) and permanent top-left HUD displaying Wave, Enemies Remaining, Nearest Enemy distance/direction, Bullet-Time energy, and Active Perks.
