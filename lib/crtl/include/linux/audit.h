/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <linux/audit.h>, PARTIAL: the AUDIT_ARCH_* values, which name a
 * syscall ABI as the ELF machine number plus a 64-bit and a little-endian bit.
 * A seccomp filter checks seccomp_data.arch against the one it was written
 * for (dhcpcd's privsep-linux.c); seccomp hands them out too. The audit
 * subsystem's netlink messages, rule fields and operators are not here.
 */
#ifndef _CRTL_LINUX_AUDIT_H
#define _CRTL_LINUX_AUDIT_H
#include <linux/types.h>
#include <linux/elf-em.h>

#define AUDIT_ARCH 11   /* the rule field that compares the arch */

#define __AUDIT_ARCH_CONVENTION_MASK       0x30000000
#define __AUDIT_ARCH_CONVENTION_MIPS64_N32 0x20000000
#define __AUDIT_ARCH_64BIT 0x80000000
#define __AUDIT_ARCH_LE    0x40000000

#define AUDIT_ARCH_AARCH64     (EM_AARCH64 | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_ALPHA       (EM_ALPHA | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_ARCOMPACT   (EM_ARCOMPACT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_ARCOMPACTBE (EM_ARCOMPACT)
#define AUDIT_ARCH_ARCV2       (EM_ARCV2 | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_ARCV2BE     (EM_ARCV2)
#define AUDIT_ARCH_ARM         (EM_ARM | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_ARMEB       (EM_ARM)
#define AUDIT_ARCH_C6X         (EM_TI_C6000 | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_C6XBE       (EM_TI_C6000)
#define AUDIT_ARCH_CRIS        (EM_CRIS | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_CSKY        (EM_CSKY | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_FRV         (EM_FRV)
#define AUDIT_ARCH_H8300       (EM_H8_300)
#define AUDIT_ARCH_HEXAGON     (EM_HEXAGON)
#define AUDIT_ARCH_I386        (EM_386 | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_IA64        (EM_IA_64 | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_M32R        (EM_M32R)
#define AUDIT_ARCH_M68K        (EM_68K)
#define AUDIT_ARCH_MICROBLAZE  (EM_MICROBLAZE)
#define AUDIT_ARCH_MIPS        (EM_MIPS)
#define AUDIT_ARCH_MIPSEL      (EM_MIPS | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_MIPS64      (EM_MIPS | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_MIPS64N32   (EM_MIPS | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_CONVENTION_MIPS64_N32)
#define AUDIT_ARCH_MIPSEL64    (EM_MIPS | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_MIPSEL64N32 (EM_MIPS | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE | __AUDIT_ARCH_CONVENTION_MIPS64_N32)
#define AUDIT_ARCH_NDS32       (EM_NDS32 | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_NDS32BE     (EM_NDS32)
#define AUDIT_ARCH_NIOS2       (EM_ALTERA_NIOS2 | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_OPENRISC    (EM_OPENRISC)
#define AUDIT_ARCH_PARISC      (EM_PARISC)
#define AUDIT_ARCH_PARISC64    (EM_PARISC | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_PPC         (EM_PPC)
#define AUDIT_ARCH_PPC64       (EM_PPC64 | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_PPC64LE     (EM_PPC64 | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_RISCV32     (EM_RISCV | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_RISCV64     (EM_RISCV | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_S390        (EM_S390)
#define AUDIT_ARCH_S390X       (EM_S390 | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_SH          (EM_SH)
#define AUDIT_ARCH_SHEL        (EM_SH | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_SH64        (EM_SH | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_SHEL64      (EM_SH | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_SPARC       (EM_SPARC)
#define AUDIT_ARCH_SPARC64     (EM_SPARCV9 | __AUDIT_ARCH_64BIT)
#define AUDIT_ARCH_TILEGX      (EM_TILEGX | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_TILEGX32    (EM_TILEGX | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_TILEPRO     (EM_TILEPRO | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_UNICORE     (EM_UNICORE | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_X86_64      (EM_X86_64 | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_XTENSA      (EM_XTENSA)
#define AUDIT_ARCH_LOONGARCH32 (EM_LOONGARCH | __AUDIT_ARCH_LE)
#define AUDIT_ARCH_LOONGARCH64 (EM_LOONGARCH | __AUDIT_ARCH_64BIT | __AUDIT_ARCH_LE)

/* The netlink message types (1000-2999), kernel uapi values: systemd
   generates its audit type-name table from every AUDIT_<NAME> <4 digits>
   this header defines (AUDIT_GET ...). feature-crtl-systemd-tail-batch-2 */
#define AUDIT_GET                    1000
#define AUDIT_SET                    1001
#define AUDIT_LIST                   1002
#define AUDIT_ADD                    1003
#define AUDIT_DEL                    1004
#define AUDIT_USER                   1005
#define AUDIT_LOGIN                  1006
#define AUDIT_WATCH_INS              1007
#define AUDIT_WATCH_REM              1008
#define AUDIT_WATCH_LIST             1009
#define AUDIT_SIGNAL_INFO            1010
#define AUDIT_ADD_RULE               1011
#define AUDIT_DEL_RULE               1012
#define AUDIT_LIST_RULES             1013
#define AUDIT_TRIM                   1014
#define AUDIT_MAKE_EQUIV             1015
#define AUDIT_TTY_GET                1016
#define AUDIT_TTY_SET                1017
#define AUDIT_SET_FEATURE            1018
#define AUDIT_GET_FEATURE            1019
#define AUDIT_FIRST_USER_MSG         1100
#define AUDIT_USER_AVC               1107
#define AUDIT_USER_TTY               1124
#define AUDIT_LAST_USER_MSG          1199
#define AUDIT_FIRST_USER_MSG2        2100
#define AUDIT_LAST_USER_MSG2         2999
#define AUDIT_DAEMON_START           1200
#define AUDIT_DAEMON_END             1201
#define AUDIT_DAEMON_ABORT           1202
#define AUDIT_DAEMON_CONFIG          1203
#define AUDIT_SYSCALL                1300
#define AUDIT_PATH                   1302
#define AUDIT_IPC                    1303
#define AUDIT_SOCKETCALL             1304
#define AUDIT_CONFIG_CHANGE          1305
#define AUDIT_SOCKADDR               1306
#define AUDIT_CWD                    1307
#define AUDIT_EXECVE                 1309
#define AUDIT_IPC_SET_PERM           1311
#define AUDIT_MQ_OPEN                1312
#define AUDIT_MQ_SENDRECV            1313
#define AUDIT_MQ_NOTIFY              1314
#define AUDIT_MQ_GETSETATTR          1315
#define AUDIT_KERNEL_OTHER           1316
#define AUDIT_FD_PAIR                1317
#define AUDIT_OBJ_PID                1318
#define AUDIT_TTY                    1319
#define AUDIT_EOE                    1320
#define AUDIT_BPRM_FCAPS             1321
#define AUDIT_CAPSET                 1322
#define AUDIT_MMAP                   1323
#define AUDIT_NETFILTER_PKT          1324
#define AUDIT_NETFILTER_CFG          1325
#define AUDIT_SECCOMP                1326
#define AUDIT_PROCTITLE              1327
#define AUDIT_FEATURE_CHANGE         1328
#define AUDIT_REPLACE                1329
#define AUDIT_KERN_MODULE            1330
#define AUDIT_FANOTIFY               1331
#define AUDIT_TIME_INJOFFSET         1332
#define AUDIT_TIME_ADJNTPVAL         1333
#define AUDIT_BPF                    1334
#define AUDIT_EVENT_LISTENER         1335
#define AUDIT_URINGOP                1336
#define AUDIT_OPENAT2                1337
#define AUDIT_DM_CTRL                1338
#define AUDIT_DM_EVENT               1339
#define AUDIT_AVC                    1400
#define AUDIT_SELINUX_ERR            1401
#define AUDIT_AVC_PATH               1402
#define AUDIT_MAC_POLICY_LOAD        1403
#define AUDIT_MAC_STATUS             1404
#define AUDIT_MAC_CONFIG_CHANGE      1405
#define AUDIT_MAC_UNLBL_ALLOW        1406
#define AUDIT_MAC_CIPSOV4_ADD        1407
#define AUDIT_MAC_CIPSOV4_DEL        1408
#define AUDIT_MAC_MAP_ADD            1409
#define AUDIT_MAC_MAP_DEL            1410
#define AUDIT_MAC_IPSEC_ADDSA        1411
#define AUDIT_MAC_IPSEC_DELSA        1412
#define AUDIT_MAC_IPSEC_ADDSPD       1413
#define AUDIT_MAC_IPSEC_DELSPD       1414
#define AUDIT_MAC_IPSEC_EVENT        1415
#define AUDIT_MAC_UNLBL_STCADD       1416
#define AUDIT_MAC_UNLBL_STCDEL       1417
#define AUDIT_MAC_CALIPSO_ADD        1418
#define AUDIT_MAC_CALIPSO_DEL        1419
#define AUDIT_IPE_ACCESS             1420
#define AUDIT_IPE_CONFIG_CHANGE      1421
#define AUDIT_IPE_POLICY_LOAD        1422
#define AUDIT_LANDLOCK_ACCESS        1423
#define AUDIT_LANDLOCK_DOMAIN        1424
#define AUDIT_MAC_TASK_CONTEXTS      1425
#define AUDIT_MAC_OBJ_CONTEXTS       1426
#define AUDIT_FIRST_KERN_ANOM_MSG    1700
#define AUDIT_LAST_KERN_ANOM_MSG     1799
#define AUDIT_ANOM_PROMISCUOUS       1700
#define AUDIT_ANOM_ABEND             1701
#define AUDIT_ANOM_LINK              1702
#define AUDIT_ANOM_CREAT             1703
#define AUDIT_INTEGRITY_DATA         1800
#define AUDIT_INTEGRITY_METADATA     1801
#define AUDIT_INTEGRITY_STATUS       1802
#define AUDIT_INTEGRITY_HASH         1803
#define AUDIT_INTEGRITY_PCR          1804
#define AUDIT_INTEGRITY_RULE         1805
#define AUDIT_INTEGRITY_EVM_XATTR    1806
#define AUDIT_INTEGRITY_POLICY_RULE  1807
#define AUDIT_INTEGRITY_USERSPACE    1808
#define AUDIT_KERNEL                 2000
#define AUDIT_MESSAGE_TEXT_MAX       8560

#endif
