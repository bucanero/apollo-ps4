/*
*   LAN save sharing: host and client
*
*   Host: serves this system's saves to other Apollo apps on the LAN, in the
*   Online DB layout they already read (see ReadOnlineList / ReadOnlineSaves):
*
*     /db/<PLAT>/games.txt              TITLEID=Game name
*     /db/<PLAT>/<TITLEID>/saves.txt    <n>.zip=[folder] Save name
*     /db/<PLAT>/<TITLEID>/<n>.zip      the save, zipped on request
*     /db/<PLAT>/<TITLEID>/icon0.png    the title's icon
*
*   PLAT is PS4 (zipped save folder), PS2 and PS1 (zipped .PSV) or DC (zipped
*   .VMI + .VMS), the same formats as the official Online DB.
*
*   PS4 saves come from the HDD (mounted read-only to zip them) and from USB
*   (decrypted saves in PS4/APOLLO/). PS1, PS2 and DC saves come from the
*   memory card images on USB and the HDD, including the cards inside PS2
*   Classics saves. A save's card (and the PS4 save holding it) is opened again
*   when it's downloaded; requests that mount saves or open cards run one at a
*   time. The host also answers LAN discovery probes (UDP port 8099).
*
*   Client: finds the hosts on the LAN, and points the Online DB menu at the
*   one the user picks (lan_db_url) until they leave it.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <pthread.h>
#include <orbis/NetCtl.h>
#include <orbis/SaveData.h>
#include <mini18n.h>
#include <dbglogger.h>
#include <dbglogger_web.h>

#include "saves.h"
#include "common.h"
#include "settings.h"
#include "util.h"
#include "ps1card.h"
#include "mcio.h"
#include "dccard.h"
#include <lan_discovery.h>
#include "lan_host.h"
#include "ps2icon.h"
#include "svpng.h"

#define LAN_HOST_TMP        APOLLO_LOCAL_CACHE "lanhost/"
#define LAN_HOST_WORK       LAN_HOST_TMP "work/"

// Apollo's discovery protocol (dbglogger's lan_discovery.h), set before every
// use: UDP port 8099 (not 987: the PS4 system uses it for Remote Play discovery)
#define APOLLO_DISCOVER_PORT    8099
#define APOLLO_DISCOVER_PROBE   "APOLLO? 1 "
#define APOLLO_DISCOVER_REPLY   "APOLLO! 1 "

static void apollo_discover_setup(void)
{
	lan_disc_setup(APOLLO_DISCOVER_PORT, APOLLO_DISCOVER_PROBE, APOLLO_DISCOVER_REPLY);
}

enum { HOST_PS4, HOST_PS2, HOST_PS1, HOST_DC, HOST_PLAT_COUNT };

static const char* plat_names[HOST_PLAT_COUNT] = { "PS4", "PS2", "PS1", "DC" };

typedef struct
{
	int plat;           // HOST_PS4 ...
	char key[24];       // title ID, safe for a URL path
	char* name;         // save name
	char* game;         // DC: the game's name in DATA/dcsavedb.txt, or NULL
	char* dir_name;     // PS4 save folder, PS2 save folder in the card, PS1/DC save file name
	char* path;         // PS4 USB: save folder; cards: card image path (inside the mount if mnt_dir is set)
	char* where;        // "HDD", "USB 0", or the card's file name
	int slot;           // PS1 slot or DC directory index
	char* icon;         // PS2 card saves: the icon file in the save folder
	char* mnt_title;    // the HDD save to mount first (PS4 HDD saves, cards in PS2 Classics saves), or NULL
	char* mnt_dir;
} host_save_t;

static struct
{
	host_save_t* saves;
	int count, alloc;
	int per_plat[HOST_PLAT_COUNT];

	pthread_mutex_t lock;
	int zip_id;

	volatile int disc_run;
	pthread_t disc_tid;
	char disc_info[LAN_DISC_INFO_LEN];
} host;

char lan_db_url[256];
int lan_connect_request;

/* --- HDD save mounts ----------------------------------------------------- */

static int mount_save(const char* title_id, const char* dir_name, uint32_t mode, char* mount)
{
	save_entry_t save;

	memset(&save, 0, sizeof(save));
	save.title_id = (char*) title_id;
	save.dir_name = (char*) dir_name;
	save.flags = SAVE_FLAG_PS4 | SAVE_FLAG_HDD;

	return orbis_SaveMount(&save, mode, mount);
}

/* --- index --------------------------------------------------------------- */

static void make_key(char* out, size_t len, const char* title_id)
{
	size_t i = 0;

	if (!title_id || !title_id[0])
		title_id = "UNKNOWN";

	for (; *title_id && i + 1 < len; title_id++)
		out[i++] = (isalnum((uint8_t)*title_id) || *title_id == '-' || *title_id == '_') ? *title_id : '_';
	out[i] = 0;
}

/*
 * Dreamcast saves have no title ID: a game names its VMU files freely
 * (SONICADV_002, SONICADV_501, ...). DATA/dcsavedb.txt, from the update pack
 * (made from apollo-saves, the same index apollo-dc has built in), maps file
 * names to Saves DB games, so a game's saves are listed together:
 *   PATTERN <TAB> GAME_ID <TAB> Game name
 * most specific first: the first match wins. Read while the index is built.
 */
static char* dc_savedb;

// The Saves DB game of a VMU file: its ID in `id`, and its name (malloc'd)
static int dc_savedb_game(const char* vmu_name, char* id, size_t id_len, char** game)
{
	const char *line, *end, *tab, *tab2;
	char pattern[64];
	size_t len;

	for (line = dc_savedb; line && *line; line = end ? end + 1 : NULL)
	{
		end = strchr(line, '\n');
		len = end ? (size_t)(end - line) : strlen(line);
		if (len && line[len - 1] == '\r')
			len--;

		if (*line == '#' || (tab = memchr(line, '\t', len)) == NULL || (size_t)(tab - line) >= sizeof(pattern) ||
			(tab2 = memchr(tab + 1, '\t', len - (tab + 1 - line))) == NULL)
			continue;

		snprintf(pattern, sizeof(pattern), "%.*s", (int)(tab - line), line);
		if (!wildcard_match_icase(vmu_name, pattern))
			continue;

		snprintf(id, id_len, "%.*s", (int)(tab2 - tab - 1), tab + 1);
		*game = strndup(tab2 + 1, len - (tab2 + 1 - line));
		return 1;
	}

	return 0;
}

static void add_save(int plat, const save_entry_t* item, const char* path, const char* where, int slot,
                     const char* mnt_title, const char* mnt_dir)
{
	host_save_t* s;

	if (host.count == host.alloc)
	{
		int n = host.alloc ? host.alloc * 2 : 64;
		host_save_t* p = realloc(host.saves, n * sizeof(host_save_t));

		if (!p)
			return;
		host.saves = p;
		host.alloc = n;
	}

	s = &host.saves[host.count++];
	memset(s, 0, sizeof(*s));
	s->plat = plat;
	make_key(s->key, sizeof(s->key), item->title_id);
	// a DC save goes with its Saves DB game, if the index knows its file name
	if (plat == HOST_DC && item->dir_name)
	{
		char id[sizeof(s->key)];

		if (dc_savedb_game(item->dir_name, id, sizeof(id), &s->game))
			make_key(s->key, sizeof(s->key), id);
	}
	s->name = strdup(item->name ? item->name : "");
	s->dir_name = strdup(item->dir_name ? item->dir_name : "");
	s->path = strdup(path ? path : "");
	s->where = strdup(where);
	s->slot = slot;
	// a PS2 card save's path is "<card>\n<folder>/\n<icon file>"
	if (plat == HOST_PS2 && item->path && strrchr(item->path, '\n'))
		s->icon = strdup(strrchr(item->path, '\n') + 1);
	s->mnt_title = mnt_title ? strdup(mnt_title) : NULL;
	s->mnt_dir = mnt_dir ? strdup(mnt_dir) : NULL;
	host.per_plat[plat]++;
}

// Where a card's saves come from: "<where>: <folder>/<card file>". The file
// name alone repeats (SCEVMC0.VME in every PS2 Classics save, POPS's SLOT0.VMC).
static void card_label(char* out, size_t len, const char* where, const char* path)
{
	const char *file = strrchr(path, '/'), *dir = file;

	if (!file)
	{
		snprintf(out, len, "%s: %s", where, path);
		return;
	}

	while (dir > path && dir[-1] != '/')
		dir--;

	snprintf(out, len, "%s: %s", where, (dir > path) ? dir : file + 1);
}

static int card_plat(const save_entry_t* card)
{
	return (card->flags & SAVE_FLAG_PS1) ? HOST_PS1 : (card->flags & SAVE_FLAG_DC) ? HOST_DC : HOST_PS2;
}

// Adds the saves inside a memory card image. A card inside an HDD save
// (SAVE_FLAG_HDD) has the card's file name as path, and the save's IDs.
static void index_card(const save_entry_t* card, const char* where)
{
	char label[128];
	char mount[ORBIS_SAVE_DATA_DIRNAME_DATA_MAXSIZE];
	char path[256];
	list_t* list;
	list_node_t* node;
	save_entry_t* item;
	int plat = card_plat(card);
	int inner = (card->flags & SAVE_FLAG_HDD) != 0;
	int type = (plat == HOST_PS2) ? FILE_TYPE_PS2 : (plat == HOST_PS1) ? FILE_TYPE_PS1 : FILE_TYPE_DC;

	snprintf(path, sizeof(path), "%s", card->path);
	if (inner)
	{
		// read-write, as the menu opens them: the card code opens PS2 cards "r+b"
		if (!mount_save(card->title_id, card->dir_name, ORBIS_SAVE_DATA_MOUNT_MODE_RDWR, mount))
			return;

		snprintf(path, sizeof(path), APOLLO_SANDBOX_PATH "%s", mount, card->path);
	}

	LOG("[LAN host] reading %s card %s", plat_names[plat], path);
	list = (plat == HOST_PS2) ? ReadVmc2List(path) : (plat == HOST_PS1) ? ReadVmc1List(path) : ReadVmuList(path);
	// a card inside an HDD save: "<where>: <save folder>/<card file>"
	if (inner)
		snprintf(label, sizeof(label), "%s: %s/%s", where, card->dir_name, card->path);
	else
		card_label(label, sizeof(label), where, card->path);

	if (list)
	{
		for (node = list_head(list); (item = list_get(node)); node = list_next(node))
			if (item->type == type)
				add_save(plat, item, card->path, label, item->blocks,
					inner ? card->title_id : NULL, inner ? card->dir_name : NULL);

		UnloadGameList(list);
	}

	if (plat == HOST_PS2)
		mcio_vmcFinish();
	if (inner)
		orbis_SaveUmount(mount);
}

// Adds a save list (the HDD's or a USB drive's): PS4 saves, and the saves in its memory cards
static void index_list(list_t* list, const char* where)
{
	list_node_t* node;
	save_entry_t* item;

	if (!list)
		return;

	for (node = list_head(list); (item = list_get(node)); node = list_next(node))
	{
		// locked saves (PS4/SAVEDATA/ on USB) are still encrypted: not shared
		if (item->type == FILE_TYPE_PS4 && !(item->flags & SAVE_FLAG_LOCKED))
		{
			if (item->flags & SAVE_FLAG_HDD)
				add_save(HOST_PS4, item, NULL, where, 0, item->title_id, item->dir_name);
			else
				add_save(HOST_PS4, item, item->path, where, 0, NULL, NULL);
		}
		else if (item->type == FILE_TYPE_VMC && (item->flags & SAVE_FLAG_VMC))
			index_card(item, where);
	}

	UnloadGameList(list);
}

static void free_index(void)
{
	for (int i = 0; i < host.count; i++)
	{
		free(host.saves[i].name);
		free(host.saves[i].game);
		free(host.saves[i].dir_name);
		free(host.saves[i].path);
		free(host.saves[i].where);
		free(host.saves[i].mnt_title);
		free(host.saves[i].mnt_dir);
		free(host.saves[i].icon);
	}

	free(host.saves);
	host.saves = NULL;
	host.count = host.alloc = 0;
	memset(host.per_plat, 0, sizeof(host.per_plat));
}

static void build_index(void)
{
	char path[256];

	free_index();
	dc_savedb = readTextFile(APOLLO_DATA_PATH "dcsavedb.txt");

	snprintf(path, sizeof(path), SAVES_DB_PATH, apollo_config.user_id);
	index_list(ReadUserList(path), "HDD");

	for (int i = 0; i < MAX_USB_DEVICES; i++)
	{
		char where[16];

		snprintf(path, sizeof(path), USB_PATH, i);
		if (dir_exists(path) != SUCCESS)
			continue;

		snprintf(where, sizeof(where), "USB %d", i);
		index_list(ReadUsbList(path), where);
	}

	free(dc_savedb);
	dc_savedb = NULL;

	LOG("[LAN host] %d saves: PS4 %d, PS2 %d, PS1 %d, DC %d", host.count,
		host.per_plat[HOST_PS4], host.per_plat[HOST_PS2], host.per_plat[HOST_PS1], host.per_plat[HOST_DC]);
}

/* --- exports ------------------------------------------------------------- */

static int zip_ps4_save(const host_save_t* s, const char* zip)
{
	char mount[ORBIS_SAVE_DATA_DIRNAME_DATA_MAXSIZE];
	char *base, *path;
	int ok;

	if (s->mnt_dir)
	{
		if (!mount_save(s->mnt_title, s->mnt_dir, ORBIS_SAVE_DATA_MOUNT_MODE_RDONLY, mount))
			return 0;

		asprintf(&path, APOLLO_SANDBOX_PATH, mount);
		asprintf(&base, APOLLO_SANDBOX_PATH, "");
	}
	else
	{
		path = strdup(s->path);
		base = strdup(s->path);
	}

	// the zip holds the save folder: "<folder>/sce_sys/param.sfo", ...
	*strrchr(base, '/') = 0;
	*strrchr(base, '/') = 0;
	ok = zip_directory(base, path, zip);

	if (s->mnt_dir)
		orbis_SaveUmount(mount);

	free(base);
	free(path);
	return ok;
}

// Opens the card of save `s` (mounting the HDD save it's in, if any)
static int card_open(const host_save_t* s, char* mount)
{
	char path[256];
	int ok;

	snprintf(path, sizeof(path), "%s", s->path);
	if (s->mnt_dir)
	{
		// read-write, as the menu opens them: the card code opens PS2 cards "r+b"
		if (!mount_save(s->mnt_title, s->mnt_dir, ORBIS_SAVE_DATA_MOUNT_MODE_RDWR, mount))
			return 0;

		snprintf(path, sizeof(path), APOLLO_SANDBOX_PATH "%s", mount, s->path);
	}

	ok = (s->plat == HOST_PS2) ? (mcio_vmcInit(path) >= 0) :
		(s->plat == HOST_PS1) ? openMemoryCard(path, 0) : dccard_open(path);

	if (!ok && s->plat == HOST_PS2)
		mcio_vmcFinish();
	if (!ok && s->mnt_dir)
		orbis_SaveUmount(mount);

	return ok;
}

static void card_close(const host_save_t* s, const char* mount)
{
	if (s->plat == HOST_PS2)
		mcio_vmcFinish();
	if (s->mnt_dir)
		orbis_SaveUmount(mount);
}

static int zip_card_save(const host_save_t* s, const char* zip)
{
	char mount[ORBIS_SAVE_DATA_DIRNAME_DATA_MAXSIZE];
	int ok;

	clean_directory(LAN_HOST_WORK, "");
	if (!card_open(s, mount))
		return 0;

	if (s->plat == HOST_PS2)
		ok = vmc_export_psv(s->dir_name, LAN_HOST_WORK);
	else if (s->plat == HOST_PS1)
		ok = saveSingleSave(LAN_HOST_WORK, s->slot, PS1SAVE_PSV);
	else
		ok = dccard_export_vmi(s->slot, LAN_HOST_WORK);

	card_close(s, mount);

	// a flat zip of what the export wrote: one .PSV, or a .VMI and its .VMS
	ok = ok && zip_directory(LAN_HOST_TMP "work", LAN_HOST_WORK, zip);
	clean_directory(LAN_HOST_WORK, "");

	return ok;
}

// A card save's icon as a new PNG file in LAN_HOST_TMP. Returns the malloc'd path, or NULL.
static char* export_icon(const host_save_t* s)
{
	char mount[ORBIS_SAVE_DATA_DIRNAME_DATA_MAXSIZE];
	uint8_t* rgba = NULL;
	char* png = NULL;
	int size = 0;
	FILE* fp;

	pthread_mutex_lock(&host.lock);

	if (card_open(s, mount))
	{
		switch (s->plat)
		{
		case HOST_PS1:
			rgba = getIconRGBA(s->slot, 0);
			size = 16;
			break;

		case HOST_PS2:
			rgba = s->icon ? getIconPS2(s->dir_name, s->icon) : NULL;
			size = PS2ICON_SIZE;
			break;

		case HOST_DC:
			rgba = dccard_get_icon(s->slot);
			size = 32;
			break;
		}

		card_close(s, mount);
	}

	if (rgba && asprintf(&png, LAN_HOST_TMP "%d.png", ++host.zip_id) > 0 && (fp = fopen(png, "wb")) != NULL)
	{
		svpng(fp, size, size, rgba, 1);
		fclose(fp);
	}
	else
	{
		free(png);
		png = NULL;
	}

	pthread_mutex_unlock(&host.lock);
	free(rgba);

	return png;
}

// Zips save `s` to a new file in LAN_HOST_TMP. Returns the malloc'd path, or NULL.
static char* export_save(const host_save_t* s)
{
	char* zip;
	int ok;

	pthread_mutex_lock(&host.lock);

	if (asprintf(&zip, LAN_HOST_TMP "%d.zip", ++host.zip_id) < 0)
	{
		pthread_mutex_unlock(&host.lock);
		return NULL;
	}

	ok = (s->plat == HOST_PS4) ? zip_ps4_save(s, zip) : zip_card_save(s, zip);

	pthread_mutex_unlock(&host.lock);

	if (!ok || file_exists(zip) != SUCCESS)
	{
		LOG("[LAN host] error zipping %s save '%s'", plat_names[s->plat], s->dir_name);
		unlink_secure(zip);
		free(zip);
		return NULL;
	}

	return zip;
}

/* --- web ----------------------------------------------------------------- */

static int text_reply(web_response_t* out, char* buf, size_t len, const char* type)
{
	if (!buf)
		buf = strdup("");
	if (!buf)
		return 0;

	out->data = buf;
	out->size = len;
	strncpy(out->type, type, sizeof(out->type) - 1);
	return 1;
}

static int find_plat(const char* name, size_t len)
{
	for (int i = 0; i < HOST_PLAT_COUNT; i++)
		if (strlen(plat_names[i]) == len && strncmp(plat_names[i], name, len) == 0)
			return i;

	return -1;
}

// "/db/" page: what's shared, for a web browser
static int index_page(web_response_t* out)
{
	char* buf = NULL;
	size_t len = 0;

	web_printf(&buf, &len, "<html><head><meta charset=\"UTF-8\"><title>Apollo LAN host</title></head>"
		"<body style=\"font-family: sans-serif\"><h1>Apollo Save Tool - PlayStation 4</h1>"
		"<p>Set another Apollo app's Online DB URL to this page's address to browse these saves.</p><ul>");

	for (int p = 0; p < HOST_PLAT_COUNT; p++)
		web_printf(&buf, &len, "<li><a href=\"/db/%s/games.txt\">%s</a>: %d saves</li>", plat_names[p], plat_names[p], host.per_plat[p]);

	web_printf(&buf, &len, "</ul></body></html>");
	return text_reply(out, buf, len, ".html");
}

static int games_txt(int plat, web_response_t* out)
{
	char* buf = NULL;
	size_t len = 0;

	for (int i = 0; i < host.count; i++)
	{
		int seen = 0;

		if (host.saves[i].plat != plat)
			continue;

		// one line per title, named after its first save
		for (int j = 0; j < i && !seen; j++)
			seen = (host.saves[j].plat == plat && strcmp(host.saves[j].key, host.saves[i].key) == 0);

		if (!seen)
			web_printf(&buf, &len, "%s=%s\r\n", host.saves[i].key,
				host.saves[i].game ? host.saves[i].game : host.saves[i].name);
	}

	return text_reply(out, buf, len, ".txt");
}

static int saves_txt(int plat, const char* key, web_response_t* out)
{
	char* buf = NULL;
	size_t len = 0;

	for (int i = 0; i < host.count; i++)
	{
		const host_save_t* s = &host.saves[i];

		if (s->plat == plat && strcmp(s->key, key) == 0)
			web_printf(&buf, &len, "%d.zip=[%s] %s (%s)\r\n", i, s->dir_name, s->name, s->where);
	}

	return buf ? text_reply(out, buf, len, ".txt") : 0;
}

// The title's icon, from its first save that has one
static int icon_png(int plat, const char* key, web_response_t* out)
{
	for (int i = 0; i < host.count; i++)
	{
		const host_save_t* s = &host.saves[i];

		if (s->plat != plat || strcmp(s->key, key) != 0)
			continue;

		if (plat != HOST_PS4)
		{
			if ((out->data = export_icon(s)) != NULL)
				return 1;
			continue;
		}

		if (s->mnt_dir)
			asprintf(&out->data, SAVE_ICON_PATH_HDD "%s/%s_icon0.png", apollo_config.user_id, s->mnt_title, s->mnt_dir);
		else
			asprintf(&out->data, "%ssce_sys/icon0.png", s->path);

		if (file_exists(out->data) == SUCCESS)
			return 1;

		free(out->data);
		out->data = NULL;
	}

	return 0;
}

static int lan_host_handler(web_request_t* req, web_response_t* out, void* usr_data)
{
	const char *res = req->resource, *p, *q;
	char key[24], file[32];
	int plat;

	(void) usr_data;

	if (strcmp(res, "/") == 0 || strcmp(res, "/db") == 0 || strcmp(res, "/db/") == 0)
		return index_page(out);

	if (strncmp(res, "/db/", 4) != 0)
		return 0;

	// /db/<PLAT>/...
	p = res + 4;
	if ((q = strchr(p, '/')) == NULL || (plat = find_plat(p, q - p)) < 0)
		return 0;

	p = q + 1;
	if (strcmp(p, "games.txt") == 0)
		return games_txt(plat, out);

	// <TITLEID>/<file>
	if ((q = strchr(p, '/')) == NULL || (size_t)(q - p) >= sizeof(key) || strchr(q + 1, '/'))
		return 0;

	snprintf(key, sizeof(key), "%.*s", (int)(q - p), p);
	snprintf(file, sizeof(file), "%s", q + 1);

	if (strcmp(file, "saves.txt") == 0)
		return saves_txt(plat, key, out);

	if (strcasecmp(file, "icon0.png") == 0)
		return icon_png(plat, key, out);

	// <n>.zip
	{
		char* end;
		long n = strtol(file, &end, 10);

		if (end == file || strcmp(end, ".zip") != 0 || n < 0 || n >= host.count ||
			host.saves[n].plat != plat || strcmp(host.saves[n].key, key) != 0)
			return 0;

		LOG("[LAN host] sending %s save '%s'", plat_names[plat], host.saves[n].dir_name);
		out->data = export_save(&host.saves[n]);
		return (out->data != NULL);
	}
}

/* --- discovery ----------------------------------------------------------- */

static void* discovery_thread(void* arg)
{
	int fd = lan_disc_responder_open();

	(void) arg;
	if (fd < 0)
	{
		LOG("[LAN host] discovery: can't bind UDP port %d", lan_disc_port());
		return NULL;
	}

	LOG("[LAN host] discovery: answering on UDP port %d", lan_disc_port());
	while (host.disc_run)
		if (lan_disc_responder_poll(fd, host.disc_info, 250) > 0)
			LOG("[LAN host] discovery: answered a probe");

	lan_disc_responder_close(fd);
	return NULL;
}

// What discovery replies say about this host. sys_name goes last: it may have spaces.
static void make_disc_info(const char* sys_name)
{
	char name[64], offers[32] = "";

	snprintf(name, sizeof(name), "%s", (sys_name && sys_name[0]) ? sys_name : "PS4");
	for (char* c = name; *c; c++)
		if (*c == '\r' || *c == '\n')
			*c = ' ';

	for (int p = 0; p < HOST_PLAT_COUNT; p++)
	{
		if (!host.per_plat[p])
			continue;
		if (offers[0])
			strcat(offers, ",");
		strcat(offers, plat_names[p]);
	}

	snprintf(host.disc_info, sizeof(host.disc_info), "plat=PS4 port=%d db=/db/ app=" APOLLO_VERSION " offers=%s name=%s",
		LAN_HOST_PORT, offers[0] ? offers : "-", name);
}

/* --- host start / stop --------------------------------------------------- */

int lan_host_start(const char* sys_name)
{
	mkdirs(LAN_HOST_WORK);
	clean_directory(LAN_HOST_WORK, "");
	clean_directory(LAN_HOST_TMP, ".zip");
	clean_directory(LAN_HOST_TMP, ".png");

	build_index();

	pthread_mutex_init(&host.lock, NULL);
	host.zip_id = 0;

	if (!web_server_start(LAN_HOST_PORT, lan_host_handler, NULL))
	{
		pthread_mutex_destroy(&host.lock);
		free_index();
		return 0;
	}

	make_disc_info(sys_name);
	apollo_discover_setup();
	host.disc_run = 1;
	if (pthread_create(&host.disc_tid, NULL, discovery_thread, NULL) != 0)
	{
		LOG("[LAN host] discovery thread not started: manual IP only");
		host.disc_run = 0;
	}

	return 1;
}

void lan_host_stop(void)
{
	if (host.disc_run)
	{
		host.disc_run = 0;
		pthread_join(host.disc_tid, NULL);
	}

	web_server_stop();
	pthread_mutex_destroy(&host.lock);

	clean_directory(LAN_HOST_WORK, "");
	clean_directory(LAN_HOST_TMP, ".zip");
	clean_directory(LAN_HOST_TMP, ".png");
	free_index();
}

int lan_host_count(int* ps4, int* ps2, int* ps1, int* dc)
{
	if (ps4) *ps4 = host.per_plat[HOST_PS4];
	if (ps2) *ps2 = host.per_plat[HOST_PS2];
	if (ps1) *ps1 = host.per_plat[HOST_PS1];
	if (dc)  *dc  = host.per_plat[HOST_DC];

	return host.count;
}

/* --- client -------------------------------------------------------------- */

int lan_find_hosts(const char* sys_name, lan_disc_host_t* hosts, int max_hosts)
{
	OrbisNetCtlInfo ip, mask;
	char info[LAN_DISC_INFO_LEN];

	memset(&ip, 0, sizeof(ip));
	memset(&mask, 0, sizeof(mask));
	if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &ip) < 0 || !ip.ip_address[0])
		return -1;
	sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_NETMASK, &mask);

	snprintf(info, sizeof(info), "plat=PS4 app=" APOLLO_VERSION " wants=PS4,PS2,PS1,DC name=%s",
		(sys_name && sys_name[0]) ? sys_name : "PS4");

	LOG("[LAN client] searching from %s/%s", ip.ip_address, mask.netmask);
	apollo_discover_setup();
	return lan_disc_search(info, ip.ip_address, mask.netmask[0] ? mask.netmask : NULL, 3000, 1000, hosts, max_hosts);
}

int lan_host_url(const lan_disc_host_t* h, char* url, size_t len)
{
	char port[8] = "8080", db[64] = "/db/";

	lan_disc_get_field(h->info, "port", port, sizeof(port));
	lan_disc_get_field(h->info, "db", db, sizeof(db));

	return snprintf(url, len, "http://%s:%s%s%s", h->ip, port, (db[0] == '/') ? "" : "/", db) < (int) len;
}

int lan_local_ip(char* ip, size_t len)
{
	OrbisNetCtlInfo info;

	memset(&info, 0, sizeof(info));
	if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) < 0 || !info.ip_address[0])
		return 0;

	snprintf(ip, len, "%s", info.ip_address);
	return 1;
}

int lan_host_url_ip(const char* ip, char* url, size_t len)
{
	unsigned int a, b, c, d;
	char extra;

	// four numbers, nothing after them but spaces
	if (sscanf(ip, "%u.%u.%u.%u %c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 || d > 255)
		return 0;

	return snprintf(url, len, "http://%u.%u.%u.%u:%d/db/", a, b, c, d, LAN_HOST_PORT) < (int) len;
}
