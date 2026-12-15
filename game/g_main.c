/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "g_local.h"

game_locals_t	game;
level_locals_t	level;
game_import_t	gi;
game_export_t	globals;
spawn_temp_t	st;

int	sm_meat_index;
int	snd_fry;
int meansOfDeath;

edict_t		*g_edicts;

cvar_t	*deathmatch;
cvar_t	*coop;
cvar_t	*dmflags;
cvar_t	*skill;
cvar_t	*fraglimit;
cvar_t	*timelimit;
cvar_t	*password;
cvar_t	*spectator_password;
cvar_t	*maxclients;
cvar_t	*maxspectators;
cvar_t	*maxentities;
cvar_t	*g_select_empty;
cvar_t	*dedicated;

cvar_t	*filterban;

cvar_t	*sv_maxvelocity;
cvar_t	*sv_gravity;

cvar_t	*sv_rollspeed;
cvar_t	*sv_rollangle;
cvar_t	*gun_x;
cvar_t	*gun_y;
cvar_t	*gun_z;

cvar_t	*run_pitch;
cvar_t	*run_roll;
cvar_t	*bob_up;
cvar_t	*bob_pitch;
cvar_t	*bob_roll;

cvar_t	*sv_cheats;

cvar_t	*flood_msgs;
cvar_t	*flood_persecond;
cvar_t	*flood_waitdelay;

cvar_t	*sv_maplist;

void SpawnEntities (char *mapname, char *entities, char *spawnpoint);
void ClientThink (edict_t *ent, usercmd_t *cmd);
qboolean ClientConnect (edict_t *ent, char *userinfo);
void ClientUserinfoChanged (edict_t *ent, char *userinfo);
void ClientDisconnect (edict_t *ent);
void ClientBegin (edict_t *ent);
void ClientCommand (edict_t *ent);
void RunEntity (edict_t *ent);
void WriteGame (char *filename, qboolean autosave);
void ReadGame (char *filename);
void WriteLevel (char *filename);
void ReadLevel (char *filename);
void InitGame (void);
void G_RunFrame (void);


//===================================================================


void ShutdownGame (void)
{
	gi.dprintf ("==== ShutdownGame ====\n");

	gi.FreeTags (TAG_LEVEL);
	gi.FreeTags (TAG_GAME);
}


/*
=================
GetGameAPI

Returns a pointer to the structure with all entry points
and global variables
=================
*/
game_export_t *GetGameAPI (game_import_t *import)
{
	gi = *import;

	globals.apiversion = GAME_API_VERSION;
	globals.Init = InitGame;
	globals.Shutdown = ShutdownGame;
	globals.SpawnEntities = SpawnEntities;

	globals.WriteGame = WriteGame;
	globals.ReadGame = ReadGame;
	globals.WriteLevel = WriteLevel;
	globals.ReadLevel = ReadLevel;

	globals.ClientThink = ClientThink;
	globals.ClientConnect = ClientConnect;
	globals.ClientUserinfoChanged = ClientUserinfoChanged;
	globals.ClientDisconnect = ClientDisconnect;
	globals.ClientBegin = ClientBegin;
	globals.ClientCommand = ClientCommand;

	globals.RunFrame = G_RunFrame;

	globals.ServerCommand = ServerCommand;

	globals.edict_size = sizeof(edict_t);

	return &globals;
}

#ifndef GAME_HARD_LINKED
// this is only here so the functions in q_shared.c and q_shwin.c can link
void Sys_Error (char *error, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	vsprintf (text, error, argptr);
	va_end (argptr);

	gi.error (ERR_FATAL, "%s", text);
}

void Com_Printf (char *msg, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	vsprintf (text, msg, argptr);
	va_end (argptr);

	gi.dprintf ("%s", text);
}

#endif

//======================================================================


/*
=================
ClientEndServerFrames
=================
*/
void ClientEndServerFrames (void)
{
	int		i;
	edict_t	*ent;

	// calc the player views now that all pushing
	// and damage has been added
	for (i=0 ; i<maxclients->value ; i++)
	{
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client)
			continue;
		ClientEndServerFrame (ent);
	}

}

/*
=================
CreateTargetChangeLevel

Returns the created target changelevel
=================
*/
edict_t *CreateTargetChangeLevel(char *map)
{
	edict_t *ent;

	ent = G_Spawn ();
	ent->classname = "target_changelevel";
	Com_sprintf(level.nextmap, sizeof(level.nextmap), "%s", map);
	ent->map = level.nextmap;
	return ent;
}

/*
=================
EndDMLevel

The timelimit or fraglimit has been exceeded
=================
*/
void EndDMLevel (void)
{
	edict_t		*ent;
	char *s, *t, *f;
	static const char *seps = " ,\n\r";

	// stay on same level flag
	if ((int)dmflags->value & DF_SAME_LEVEL)
	{
		BeginIntermission (CreateTargetChangeLevel (level.mapname) );
		return;
	}

	// see if it's in the map list
	if (*sv_maplist->string) {
		s = strdup(sv_maplist->string);
		f = NULL;
		t = strtok(s, seps);
		while (t != NULL) {
			if (Q_stricmp(t, level.mapname) == 0) {
				// it's in the list, go to the next one
				t = strtok(NULL, seps);
				if (t == NULL) { // end of list, go to first one
					if (f == NULL) // there isn't a first one, same level
						BeginIntermission (CreateTargetChangeLevel (level.mapname) );
					else
						BeginIntermission (CreateTargetChangeLevel (f) );
				} else
					BeginIntermission (CreateTargetChangeLevel (t) );
				free(s);
				return;
			}
			if (!f)
				f = t;
			t = strtok(NULL, seps);
		}
		free(s);
	}

	if (level.nextmap[0]) // go to a specific map
		BeginIntermission (CreateTargetChangeLevel (level.nextmap) );
	else {	// search for a changelevel
		ent = G_Find (NULL, FOFS(classname), "target_changelevel");
		if (!ent)
		{	// the map designer didn't include a changelevel,
			// so create a fake ent that goes back to the same level
			BeginIntermission (CreateTargetChangeLevel (level.mapname) );
			return;
		}
		BeginIntermission (ent);
	}
}

/*
=================
CheckDMRules
=================
*/
void CheckDMRules (void)
{
	int			i;
	gclient_t	*cl;

	if (level.intermissiontime)
		return;

	if (!deathmatch->value)
		return;

	if (timelimit->value)
	{
		if (level.time >= timelimit->value*60)
		{
			gi.bprintf (PRINT_HIGH, "Timelimit hit.\n");
			EndDMLevel ();
			return;
		}
	}

	if (fraglimit->value)
	{
		for (i=0 ; i<maxclients->value ; i++)
		{
			cl = game.clients + i;
			if (!g_edicts[i+1].inuse)
				continue;

			if (cl->resp.score >= fraglimit->value)
			{
				gi.bprintf (PRINT_HIGH, "Fraglimit hit.\n");
				EndDMLevel ();
				return;
			}
		}
	}
}


/*
=============
ExitLevel
=============
*/
void ExitLevel (void)
{
	int		i;
	edict_t	*ent;
	char	command [256];

	Com_sprintf (command, sizeof(command), "gamemap \"%s\"\n", level.changemap);
	gi.AddCommandString (command);
	level.changemap = NULL;
	level.exitintermission = 0;
	level.intermissiontime = 0;
	ClientEndServerFrames ();

	// clear some things before going to next level
	for (i=0 ; i<maxclients->value ; i++)
	{
		ent = g_edicts + 1 + i;
		if (!ent->inuse)
			continue;
		if (ent->health > ent->client->pers.max_health)
			ent->health = ent->client->pers.max_health;
	}

}

/*
================
G_RunFrame

Advances the world by 0.1 seconds
================
*/

void ED_CallSpawn(edict_t* ent);
void FoundTarget(edict_t* self);
void SP_monster_soldier(edict_t* self);
void SP_monster_soldier_ss(edict_t* self);
void SP_monster_infantry(edict_t* self);
void SP_monster_gunner(edict_t* self);



void GiveWaveWeapon(edict_t* player, int wave)
{
	gitem_t* weapon = NULL;
	gitem_t* ammo = NULL;
	int weapon_cycle = ((wave - 1) % 4) + 1;

	// Clears inventory so player ONLY has this wave's weapon
	memset(player->client->pers.inventory, 0, sizeof(player->client->pers.inventory));

	if (weapon_cycle == 1)
	{
		weapon = FindItem("Blaster");
	}
	else if (weapon_cycle == 2)
	{
		weapon = FindItem("Shotgun");
		ammo = FindItem("Shells");
	}
	else if (weapon_cycle == 3)
	{
		weapon = FindItem("Machinegun");
		ammo = FindItem("Bullets");
	}
	else
	{
		weapon = FindItem("Rocket Launcher");
		ammo = FindItem("Rockets");
	}

	if (weapon)
	{
		player->client->pers.inventory[ITEM_INDEX(weapon)] = 1;
		player->client->newweapon = weapon;
		ChangeWeapon(player);
	}
	if (ammo)
	{
		player->client->pers.inventory[ITEM_INDEX(ammo)] = 200;
	}
}

vec3_t	saved_spots[32];
int		num_saved_spots = 0;

void StartNextWave(edict_t* player)
{
	edict_t* spot = NULL;
	edict_t* mon;
	int spawned = 0;
	int to_spawn = 2 + game.current_wave;
	vec3_t arena_spots[6] = {
		{ -384, -448,  160 },
		{ 384, -192,  288 },
		{ 192,  576,  160 },
		{ -640,  256,  160 },
		{ 0, -832,  160 },
		{ 512,  128,  160 }
	};

	deathmatch->value = 0;

	while (spawned < to_spawn && num_saved_spots > 0)
	{
		int spot_idx = (game.current_wave * 3 + spawned * 5) % num_saved_spots;
		vec3_t dist_vec;
		int tries = 0;

		while (tries < num_saved_spots)
		{
			VectorSubtract(saved_spots[spot_idx], player->s.origin, dist_vec);
			if (VectorLength(dist_vec) >= 350.0f)
				break;
			spot_idx = (spot_idx + 1) % num_saved_spots;
			tries++;
		}

		mon = G_Spawn();
		VectorCopy(saved_spots[spot_idx], mon->s.origin);
		mon->s.origin[2] += 16;
		mon->s.angles[1] = (float)((spawned * 60) % 360);
		mon->spawnflags = 0;


		if (game.current_wave == 1)
		{
			mon->classname = "monster_soldier";
			SP_monster_soldier(mon);
		}
		else if (game.current_wave == 2)
		{
			mon->classname = "monster_soldier_ss";
			SP_monster_soldier_ss(mon);
		}
		else if (spawned % 2 == 0)
		{
			mon->classname = "monster_infantry";
			SP_monster_infantry(mon);
		}
		else
		{
			mon->classname = "monster_gunner";
			SP_monster_gunner(mon);
		}

		mon->monsterinfo.dodge = NULL;

		if (mon->inuse && player && player->inuse)
		{
			mon->enemy = player;
			mon->goalentity = player;
			mon->monsterinfo.aiflags |= AI_SOUND_TARGET;
			if (mon->monsterinfo.run)
				mon->monsterinfo.run(mon);
		}
		spawned++;
	}

	GiveWaveWeapon(player, game.current_wave);
	if (player && player->inuse && player->health > 0 && player->health < 50)
	{
		player->health = 50;
		if (player->client)
			player->client->pers.health = 50;
	}


	if (game.current_wave == 1)
		gi.centerprintf(player, "WAVE 1 INCOMING!\nEnemies: %d\n", spawned);
	else if (game.current_wave == 2)
	{
		game.bullettime_energy = 200;
		gi.centerprintf(player, "WAVE 2 INCOMING!\nPERK 1 UNLOCKED: MAX BULLET TIME 200%%!\n");
	}
	else if (game.current_wave == 3)
		gi.centerprintf(player, "WAVE 3 INCOMING!\nPERK 2 UNLOCKED: 2X BULLET TIME RECHARGE!\n");
	else if (game.current_wave == 4)
		gi.centerprintf(player, "WAVE 4 INCOMING!\nPERK 3 UNLOCKED: 2X WEAPON DAMAGE!\n");
	else if (game.current_wave == 5)
		gi.centerprintf(player, "WAVE 5 INCOMING!\nPERK 4 UNLOCKED: 50%% DAMAGE REDUCTION!\n");
	else
		gi.centerprintf(player, "WAVE %d INCOMING!\nPERK 5 UNLOCKED: +25 HP ON KILL!\n", game.current_wave);

}


int CountAliveMonsters(void)
{
	int i, alive = 0;
	edict_t* e = &g_edicts[1];
	for (i = 1; i < globals.num_edicts; i++, e++)
	{
		if (e->inuse && (e->svflags & SVF_MONSTER) && e->health > 0)
			alive++;
	}
	return alive;
}


void G_RunFrame (void)
{
	int		i;
	edict_t	*ent;

	level.framenum++;
	level.time = level.framenum*FRAMETIME;

	if (level.framenum == 1)
		game.bullettime_energy = 100;

	if (game.bullettime_active)
	{
		game.bullettime_energy -= 1;
		if (game.bullettime_energy <= 0)
		{
			game.bullettime_energy = 0;
			game.bullettime_active = false;
			if (g_edicts[1].inuse)
				gi.centerprintf(&g_edicts[1], "BULLET TIME DEPLETED!\n");
		}
	}
	else if (game.bullettime_energy < (game.current_wave >= 2 ? 200 : 100))
	{
		if (game.current_wave >= 3 || level.framenum % 2 == 0)
			game.bullettime_energy += 1;
	}

	// Infinite ammo for the current wave's weapon
	if (g_edicts[1].inuse && g_edicts[1].client && g_edicts[1].client->ammo_index > 0)
		g_edicts[1].client->pers.inventory[g_edicts[1].client->ammo_index] = 999;

		game.monsters_remaining = CountAliveMonsters();
		{

		static int last_alive = -1;
		if (game.current_wave > 0 && game.monsters_remaining != last_alive && game.monsters_remaining > 0)
		{
			gi.centerprintf(&g_edicts[1], "WAVE %d  |  ENEMIES LEFT: %d\n", game.current_wave, game.monsters_remaining);
		}
		last_alive = game.monsters_remaining;

	}

	// Strip all floor pickups once player enters the map & start Wave 1 countdown
	if (g_edicts[1].inuse && g_edicts[1].health > 0)
	{
		if (game.current_wave == 0 && game.wave_timer == 0)
		{
			edict_t* it;
			int j;
			num_saved_spots = 0;
			for (j = 1, it = &g_edicts[1]; j < globals.num_edicts; j++, it++)
			{
				if (it->inuse && it->item)
				{
					if (num_saved_spots < 32)
					{
						VectorCopy(it->s.origin, saved_spots[num_saved_spots]);
						num_saved_spots++;
					}
					G_FreeEdict(it);
				}
			}

			gi.WriteByte(svc_stufftext);
			gi.WriteString("bind b slowmo\n");
			gi.unicast(&g_edicts[1], true);

			game.wave_timer = level.framenum + 20;
		}
		else if (CountAliveMonsters() == 0)

		{
			if (game.wave_timer == 0)
			{
				game.wave_timer = level.framenum + 30;
				gi.centerprintf(&g_edicts[1], "WAVE %d CLEARED!\nNext wave in 3 seconds...\n", game.current_wave);
			}
			else if (level.framenum >= game.wave_timer)
			{
				game.wave_timer = 0;
				game.current_wave++;
				StartNextWave(&g_edicts[1]);
			}
		}
	}


	// choose a client for monsters to target this frame
	AI_SetSightClient ();

	// exit intermissions

	if (level.exitintermission)
	{
		ExitLevel ();
		return;
	}

	//
	// treat each object in turn
	// even the world gets a chance to think
	//
	ent = &g_edicts[0];
	// Initialize energy on first frame
	if (level.framenum == 1)
		game.bullettime_energy = 100;

	if (game.bullettime_active)
	{
		game.bullettime_energy -= 1;
		if (game.bullettime_energy <= 0)
		{
			game.bullettime_energy = 0;
			game.bullettime_active = false;
			if (g_edicts[1].inuse)
				gi.centerprintf(&g_edicts[1], "BULLET TIME DEPLETED!\n");
		}
	}
	else if (level.framenum % 2 == 0 && game.bullettime_energy < 100)
	{
		game.bullettime_energy += 1;
	}


	for (i=0 ; i<globals.num_edicts ; i++, ent++)
	{
		if (!ent->inuse)
			continue;

		// Will make the wave monsters glow red like SuperHot etc.
		if ((ent->svflags & SVF_MONSTER) && ent->health > 0 && g_edicts[1].inuse && g_edicts[1].health > 0)
		{
			ent->s.effects |= EF_COLOR_SHELL;
			ent->s.renderfx |= RF_SHELL_RED;
			if (!ent->enemy && level.framenum % 20 == 0)
			{
				ent->enemy = &g_edicts[1];
				ent->goalentity = &g_edicts[1];
				if (ent->monsterinfo.run)
					ent->monsterinfo.run(ent);
			}
		}


		if (game.bullettime_active && !ent->client && i > 0)
		{
			if (level.framenum % 10 != 0)
				continue;
		}


		level.current_entity = ent;

		VectorCopy (ent->s.origin, ent->s.old_origin);

		// if the ground entity moved, make sure we are still on it
		if ((ent->groundentity) && (ent->groundentity->linkcount != ent->groundentity_linkcount))
		{
			ent->groundentity = NULL;
			if ( !(ent->flags & (FL_SWIM|FL_FLY)) && (ent->svflags & SVF_MONSTER) )
			{
				M_CheckGround (ent);
			}
		}

		if (i > 0 && i <= maxclients->value)
		{
			ClientBeginServerFrame (ent);
			continue;
		}

		G_RunEntity (ent);
	}

	// see if it is time to end a deathmatch
	CheckDMRules ();

	// build the playerstate_t structures for all players
	ClientEndServerFrames ();
}

