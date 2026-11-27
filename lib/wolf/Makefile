# wolfSSL/wolfCrypt + wolfSSH static library for Xinu
LIBNAME := wolf

TOPDIR := $(abspath $(CURDIR)/../..)
LIBDIR := $(abspath $(CURDIR)/..)
WOLFSSL := $(TOPDIR)/lib/wolfssl
WOLFSSH := $(TOPDIR)/lib/wolfssh

# wolfCrypt sources (minimal set for SSH server)
WOLFCRYPT_SRCS := \
  $(WOLFSSL)/wolfcrypt/src/aes.c \
  $(WOLFSSL)/wolfcrypt/src/asn.c \
  $(WOLFSSL)/wolfcrypt/src/coding.c \
  $(WOLFSSL)/wolfcrypt/src/dh.c \
  $(WOLFSSL)/wolfcrypt/src/ecc.c \
  $(WOLFSSL)/wolfcrypt/src/error.c \
  $(WOLFSSL)/wolfcrypt/src/hash.c \
  $(WOLFSSL)/wolfcrypt/src/hmac.c \
  $(WOLFSSL)/wolfcrypt/src/kdf.c \
  $(WOLFSSL)/wolfcrypt/src/logging.c \
  $(WOLFSSL)/wolfcrypt/src/memory.c \
  $(WOLFSSL)/wolfcrypt/src/random.c \
  $(WOLFSSL)/wolfcrypt/src/rsa.c \
  $(WOLFSSL)/wolfcrypt/src/sha.c \
  $(WOLFSSL)/wolfcrypt/src/sha256.c \
  $(WOLFSSL)/wolfcrypt/src/sha512.c \
  $(WOLFSSL)/wolfcrypt/src/signature.c \
  $(WOLFSSL)/wolfcrypt/src/sp_c32.c \
  $(WOLFSSL)/wolfcrypt/src/sp_int.c \
  $(WOLFSSL)/wolfcrypt/src/wc_port.c \
  $(WOLFSSL)/wolfcrypt/src/wolfmath.c

# wolfSSL TLS layer (cliente HTTPS); se anade al mismo archive que wolfSSH.
WOLFSSL_TLS_SRCS := \
  $(WOLFSSL)/src/internal.c \
  $(WOLFSSL)/src/ssl.c \
  $(WOLFSSL)/src/tls.c \
  $(WOLFSSL)/src/keys.c \
  $(WOLFSSL)/src/x509.c \
  $(WOLFSSL)/src/wolfio.c \
  $(WOLFSSL)/src/ssl_api_cert.c \
  $(WOLFSSL)/src/ssl_api_crl_ocsp.c \
  $(WOLFSSL)/src/ssl_api_ext.c \
  $(WOLFSSL)/src/ssl_api_hs.c \
  $(WOLFSSL)/src/ssl_api_pk.c \
  $(WOLFSSL)/src/ssl_api_rw.c \
  $(WOLFSSL)/src/ssl_crypto.c \
  $(WOLFSSL)/src/ssl_err.c \
  $(WOLFSSL)/src/ssl_misc.c \
  $(WOLFSSL)/src/ssl_sess.c

# wolfSSH sources (server-only)
WOLFSSH_SRCS := \
  $(WOLFSSH)/src/internal.c \
  $(WOLFSSH)/src/io.c \
  $(WOLFSSH)/src/keygen.c \
  $(WOLFSSH)/src/log.c \
  $(WOLFSSH)/src/ossh.c \
  $(WOLFSSH)/src/port.c \
  $(WOLFSSH)/src/ssh.c \
  $(WOLFSSH)/src/wolfsftp.c \
  $(WOLFSSH)/src/wolfterm.c

PORT_SRCS := $(CURDIR)/xinu_wolf_port.c $(CURDIR)/xinu_sftp_fs.c $(CURDIR)/xinu_tls.c
SRCS := $(WOLFCRYPT_SRCS) $(WOLFSSL_TLS_SRCS) $(WOLFSSH_SRCS) $(PORT_SRCS)
OBJS := $(SRCS:.c=.o)

WOLF_CFLAGS := $(filter-out -I%,$(CFLAGS)) \
  -DWOLFSSL_USER_SETTINGS \
  -DWOLFSSL_WOLFSSH \
  -I$(CURDIR) \
  -I$(WOLFSSL) \
  -I$(WOLFSSH) \
  -I$(TOPDIR)/include \
  -I$(TOPDIR)/fatfs \
  -I$(TOPDIR)/system/platforms/$(PLATFORM) \
  -I$(TOPDIR) \
  -include $(WOLFSSL)/user_settings.h \
  -Wno-unused-function -Wno-unused-variable -Wno-unused-parameter \
  -Wno-sign-compare -Wno-strict-prototypes -Wno-missing-prototypes \
  -Wno-implicit-fallthrough -Wno-type-limits

all: $(LIBNAME).a

%.o: %.c
	@echo -e "\tCompiling $<"
	$(CC) $(DEPFLAGS) $(WOLF_CFLAGS) -c -o $@ $<

$(LIBNAME).a: $(OBJS)
	@echo -e "\tArchiving $@"
	rm -f $@
	$(AR) cr $@ $(OBJS)

install: $(LIBNAME).a
	cp $(LIBNAME).a $(LIBDIR)/$(LIBNAME).a

clean:
	rm -f $(OBJS) $(LIBNAME).a $(LIBDIR)/$(LIBNAME).a

.PHONY: all install clean
