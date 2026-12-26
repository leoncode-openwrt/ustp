#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool fail_calloc;
static unsigned int restored_ifindexes[4];
static unsigned int restored_states[4];
static unsigned int restored_count;

static void *test_calloc(size_t count, size_t size)
{
	if (fail_calloc)
		return NULL;
	return calloc(count, size);
}

#define SYSFS_CLASS_NET "sysfs"
#define calloc test_calloc
#include "../bridge_track.c"
#undef calloc

int log_level;
struct rtnl_handle rth_state;

static int record_state(struct rtnl_handle *rth, unsigned int ifindex,
                        __u8 state)
{
    (void)rth;
    assert(restored_count < 4);
    restored_ifindexes[restored_count] = ifindex;
    restored_states[restored_count] = state;
    restored_count++;
    return 0;
}

void Dprintf(int level, const char *fmt, ...);
void Dprintf(int level, const char *fmt, ...)
{
	(void)level;
	(void)fmt;
}

static int kernel_priority;
static unsigned int reads, changes, ticks;

int get_bridge_priority(char *name)
{
    (void)name;
    reads++;
    return kernel_priority;
}

int MSTP_IN_set_cist_bridge_priority(bridge_t *br, __u8 priority)
{
    tree_t *cist = GET_CIST_TREE(br);

    SET_PRIORITY_IN_IDENTIFIER(priority << 4, cist->BridgeIdentifier);
    changes++;
    return 0;
}

void MSTP_IN_one_second(bridge_t *br)
{
    (void)br;
    ticks++;
}

static void test_priority_sources(void)
{
    bridge_t br = {};
    tree_t cist = {};

    INIT_LIST_HEAD(&br.trees);
    list_add(&cist.bridge_list, &br.trees);
    list_add(&br.list, &bridges);

    kernel_priority = 32768;
    configure_priority(&br, BRIDGE_PRIORITY_FROM_SYSFS);
    assert(GET_PRIORITY_FROM_IDENTIFIER(cist.BridgeIdentifier) == 0x80);
    kernel_priority = 4096;
    bridge_one_second();
    assert(GET_PRIORITY_FROM_IDENTIFIER(cist.BridgeIdentifier) == 0x10);
    bridge_one_second();
    assert(reads == 2 && changes == 2 && ticks == 2);

    kernel_priority = -1;
    refresh_sysfs_priority(&br);
    assert(GET_PRIORITY_FROM_IDENTIFIER(cist.BridgeIdentifier) == 0x10);
    kernel_priority = 8192;
    refresh_sysfs_priority(&br);
    refresh_sysfs_priority(&br);
    assert(GET_PRIORITY_FROM_IDENTIFIER(cist.BridgeIdentifier) == 0x20);
    assert(changes == 3);

    configure_priority(&br, BRIDGE_PRIORITY_FROM_SYSFS);
    configure_priority(&br, 0);
    bridge_one_second();
    refresh_sysfs_priority(&br);
    assert(GET_PRIORITY_FROM_IDENTIFIER(cist.BridgeIdentifier) == 0);
    configure_priority(&br, 16);
    assert(reads == 6 && changes == 4 && ticks == 3);
    list_del(&br.list);
}

static void test_port_scan(void)
{
	struct dirent **names = NULL;
	int count;

	assert(mkdir(SYSFS_CLASS_NET, 0700) == 0);
	assert(mkdir(SYSFS_CLASS_NET "/br0", 0700) == 0);
	assert(mkdir(SYSFS_CLASS_NET "/br0/brif", 0700) == 0);
	assert(close(creat(SYSFS_CLASS_NET "/br0/brif/eth2", 0600)) == 0);
	assert(close(creat(SYSFS_CLASS_NET "/br0/brif/eth10", 0600)) == 0);
	count = get_port_list("br0", &names);
	assert(count == 2);
	assert(!strcmp(names[0]->d_name, "eth2"));
	assert(!strcmp(names[1]->d_name, "eth10"));
	free(names[0]);
	free(names[1]);
	free(names);

	assert(mkdir(SYSFS_CLASS_NET "/empty", 0700) == 0);
	assert(mkdir(SYSFS_CLASS_NET "/empty/brif", 0700) == 0);
	assert(get_port_list("empty", &names) == 0);
	free(names);
	assert(get_port_list("missing", &names) < 0);
}

static struct dirent **make_names(const char *first, const char *second)
{
	struct dirent **names = calloc(2, sizeof(*names));

	assert(names);
	names[0] = calloc(1, sizeof(*names[0]));
	names[1] = calloc(1, sizeof(*names[1]));
	assert(names[0] && names[1]);
	strcpy(names[0]->d_name, first);
	strcpy(names[1]->d_name, second);
	return names;
}

static void test_port_resolution_errors(void)
{
	struct dirent **names;
	int *ports = (int *)1;

	assert(resolve_port_list(NULL, 0, &ports) == 0);
	assert(ports == NULL);

	names = make_names("ustp-port-does-not-exist", "lo");
	assert(resolve_port_list(names, 2, &ports) == 0);
	assert(ports[0] == 0);
	assert(ports[1] > 0 && ports[1] == (int)if_nametoindex("lo"));
	free(ports);

	names = make_names("lo", "lo");
	fail_calloc = true;
	assert(resolve_port_list(names, 2, &ports) == -1);
	fail_calloc = false;
	assert(ports == NULL);
}

static unsigned int releases;

void MSTP_IN_delete_bridge(bridge_t *br)
{
    assert(releasing_bridge == br);
    releases++;
}

static void test_shutdown_restores_forwarding(void)
{
    bridge_t bridge = {};
    port_t first = {}, second = {};

    INIT_LIST_HEAD(&bridge.ports);
    INIT_LIST_HEAD(&first.br_list);
    INIT_LIST_HEAD(&second.br_list);
    first.bridge = &bridge;
    second.bridge = &bridge;
    first.sysdeps.if_index = 3;
    second.sysdeps.if_index = 6;
    list_add_tail(&first.br_list, &bridge.ports);
    list_add_tail(&second.br_list, &bridge.ports);

    restored_count = 0;
    /* No port, including a redundant link, may be opened on handoff. */
    release_br(&bridge, NULL);
    assert(releases == 1 && !releasing_bridge && restored_count == 0);

    release_br(&bridge, record_state);
    assert(releases == 2 && !releasing_bridge);
    assert(restored_count == 2);
    assert(restored_ifindexes[0] == 3);
    assert(restored_ifindexes[1] == 6);
    assert(restored_states[0] == BR_STATE_FORWARDING);
    assert(restored_states[1] == BR_STATE_FORWARDING);
}

int main(void)
{
	char dir[] = "/tmp/ustp-XXXXXX";

	assert(mkdtemp(dir));
	assert(chdir(dir) == 0);
	test_port_scan();
	test_port_resolution_errors();
	test_shutdown_restores_forwarding();
	test_priority_sources();
	assert(system("rm -rf sysfs") == 0);
	assert(chdir("/") == 0);
	assert(rmdir(dir) == 0);
	return 0;
}
