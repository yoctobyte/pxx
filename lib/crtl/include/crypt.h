/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <crypt.h> -- one-way password hashing (crypt(3)).
 *
 * Found building dropbear (feature-c-dropbear-builds-with-pxx):
 * svr-authpasswd.c compares crypt(password, stored_hash) with the stored
 * hash.
 */
#ifndef _CRTL_CRYPT_H
#define _CRTL_CRYPT_H

char *crypt(const char *key, const char *salt);

/* libxcrypt's reentrant interface, with its layout (32768 bytes in all), so
   an object built against the host's <crypt.h> agrees with this one. */
#define CRYPT_OUTPUT_SIZE 384
#define CRYPT_MAX_PASSPHRASE_SIZE 512
#define CRYPT_DATA_RESERVED_SIZE 767
#define CRYPT_DATA_INTERNAL_SIZE 30720
struct crypt_data {
  char output[CRYPT_OUTPUT_SIZE];
  char setting[CRYPT_OUTPUT_SIZE];
  char input[CRYPT_MAX_PASSPHRASE_SIZE];
  char reserved[CRYPT_DATA_RESERVED_SIZE];
  char initialized;
  char internal[CRYPT_DATA_INTERNAL_SIZE];
};
char *crypt_r(const char *key, const char *salt, struct crypt_data *data);

/* libxcrypt's salt generation, for the methods crypt() here implements:
   "$6$" (the preferred one), "$5$", "$1$". count is the SHA-crypt rounds
   (0 = the default, left out of the setting); rbytes NULL = getrandom.
   Any other prefix fails with EINVAL. feature-crtl-crypt-gensalt */
#define CRYPT_GENSALT_OUTPUT_SIZE 192
#define CRYPT_GENSALT_IMPLEMENTS_DEFAULT_PREFIX 1
#define CRYPT_GENSALT_IMPLEMENTS_AUTO_ENTROPY 1
const char *crypt_preferred_method(void);
char *crypt_gensalt(const char *prefix, unsigned long count, const char *rbytes, int nrbytes);
char *crypt_gensalt_rn(const char *prefix, unsigned long count, const char *rbytes, int nrbytes,
                       char *output, int output_size);
char *crypt_gensalt_ra(const char *prefix, unsigned long count, const char *rbytes, int nrbytes);

/* libxcrypt's crypt_ra: crypt_r with a scratch area it allocates
   (realloc'd to sizeof(struct crypt_data)) and the caller frees. *data NULL
   / *size 0 on the first call. */
char *crypt_ra(const char *phrase, const char *setting, void **data, int *size);

#endif
