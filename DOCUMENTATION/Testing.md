# Acceptance tests / Приёмка
- Fresh install: startup log, no DBC/script errors, client login with MPQ.
- GM .gobject add 900004; pile model, instant loot, 3–5 normal, independent 30%/10% extra, full bags and simultaneous click, respawn 2–10 s.
- .additem 900001 20 (also 900002/900003); GM off, two players in raid. Icons, tooltip, consumption, range 30, LOS, cooldown 1/3/5 s and shared 1 s.
- Normal knockdown 2 s, hardpacked approximate 10 yd, huge stun 3 s, ground targeting, radius 5 yd (inside/outside), empty ground snowflakes and sound. Mist not required.
- Immunity during control + 2 s, repeated hit does not extend; outsiders, party, NPC, self, BG/arena, death/logout/teleport/leave raid, flying and vehicle restrictions. Check mount/water/jump and trinket/DR behavior.
- Save logs; verify rollback on test realm. Full clean install and final regression not yet performed.
