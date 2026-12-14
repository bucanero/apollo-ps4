#ifndef _APOLLO_LAN_HOST_H_
#define _APOLLO_LAN_HOST_H_

#include <stddef.h>
#include <lan_discovery.h>

// The port every Apollo host serves its saves on (as an Online DB at /db/)
#define LAN_HOST_PORT       8080

// LAN save sharing: see source/lan_host.c

// Host: indexes the saves and starts the web server (port 8080) and the
// discovery responder (UDP 8099), which tells clients `sys_name` (the system
// name, from the APOLLO_HOST_SYS_NAME host callback). Returns 1 on success,
// 0 if the web server can't start.
int lan_host_start(const char* sys_name);

// Stops both and frees the index
void lan_host_stop(void);

// Number of saves shared, in total and per platform (any pointer may be NULL)
int lan_host_count(int* ps4, int* ps2, int* ps1, int* dc);

// Client: looks for hosts for a few seconds. Returns how many were found
// (stored in `hosts`), or -1 with no network.
int lan_find_hosts(const char* sys_name, lan_disc_host_t* hosts, int max_hosts);

// A host's Online DB URL ("http://<ip>:<port>/db/"). Returns 1 if it fits.
int lan_host_url(const lan_disc_host_t* h, char* url, size_t len);

// This system's IP address on the LAN (a dotted quad). Returns 1 if it has one.
int lan_local_ip(char* ip, size_t len);

// The Online DB URL of a host at `ip`, typed in by the user when discovery
// doesn't find it: always the standard port and path ("http://<ip>:8080/db/").
// Returns 1 if ip is an IPv4 address (a.b.c.d) and the URL fits.
int lan_host_url_ip(const char* ip, char* url, size_t len);

// While set, the Online DB menu reads this URL instead of the configured one
extern char lan_db_url[256];

// Set when the user picks a host: the menu then opens the Online DB on it
extern int lan_connect_request;

#endif
