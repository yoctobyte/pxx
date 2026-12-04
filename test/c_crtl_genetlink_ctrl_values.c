/* crtl <linux/genetlink.h>: the CTRL_* values, crtl alone vs gcc with the host kernel headers. libnl-tiny, wpa_supplicant nl80211. */
#include <stdio.h>
#include <linux/genetlink.h>
int main(void){printf("ATTR_MCAST_GROUPS %d POLICY %d OP_POLICY %d OP %d MAX %d\nOP_UNSPEC %d OP_ID %d OP_FLAGS %d OP_MAX %d\nGRP_ID %d GRP_MAX %d\nCMD_GETPOLICY %d CMD_MAX %d\n", CTRL_ATTR_MCAST_GROUPS, CTRL_ATTR_POLICY, CTRL_ATTR_OP_POLICY, CTRL_ATTR_OP, CTRL_ATTR_MAX, CTRL_ATTR_OP_UNSPEC, CTRL_ATTR_OP_ID, CTRL_ATTR_OP_FLAGS, CTRL_ATTR_OP_MAX, CTRL_ATTR_MCAST_GRP_ID, CTRL_ATTR_MCAST_GRP_MAX, CTRL_CMD_GETPOLICY, CTRL_CMD_MAX);return 0;}
