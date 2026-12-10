# TrinityCore_Snowballs
Add 3 new types of snowballs for gameplay

**Quick Installation Guide**

**Requirements:** TrinityCore 3.3.5a (12340), C++ source access and MySQL database access. Eluna is not required.

1. Back up your server, databases, source code and DBC files.
2. Run `SQL/00_preflight.sql` and check for ID conflicts.
3. Verify and apply `CPP/core_hooks.patch` to the TrinityCore source code.
4. Copy `festival_snowballs.cpp` to `src/server/scripts/Custom/`.
5. Register `AddSC_festival_snowballs()` in `custom_script_loader.cpp`.
6. Enable Custom Scripts and compile TrinityCore in Release mode.
7. Stop the server and execute `SQL/01_install.sql` in the world database.
8. Add the settings from `CONFIG/festival_snowballs.conf.dist` to `worldserver.conf`.
9. Install or merge the DBC files from `SERVER/dbc/`.
10. Copy `CLIENT/patch-S.MPQ` to the WoW client's `Data` folder, provided there are no conflicts with existing custom DBCs.
11. Clear the client Cache folder, start the server and test the content.

**GM Testing Commands:**

```
.additem 900001 20
.additem 900002 20
.additem 900003 20
.gobject add 900004
```

**Important:** Do not overwrite existing custom DBC modifications. Merge the required records instead.

**Reference TrinityCore revision:** `273b004df040`

**Release status:** Release Candidate. Compatibility with other TrinityCore revisions must be verified before production deployment.

Detailed installation and rollback instructions are available in the `DOCUMENTATION` folder.


## Item IDs

| Item ID | Item Name |
|---------|-----------|
| 900001 | Festival Snowball |
| 900002 | Festival Hardpacked Snowball |
| 900003 | Festival Huge Snowball |

## Spell IDs

| Spell ID | Spell Name |
|----------|------------|
| 90001 | Festival Snowball |
| 90002 | Festival Hardpacked Snowball |
| 90003 | Festival Huge Snowball |

## GameObject IDs

| GameObject ID | GameObject Name |
|---------------|-----------------|
| 900004 | Festival Snow Pile |

## Additional Custom IDs

| ID | Type |
|----|------|
| 9000 | Spell Cooldown Category |
| 90000 | SpellVisual |
| 90000 | SpellVisualKit |

## GM Commands

```
.additem 900001 20
.additem 900002 20
.additem 900003 20
.gobject add 900004
```
