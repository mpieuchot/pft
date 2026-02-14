#	$OpenBSD$

PROG=	pft

DPADD=	${LIBPTHREAD}
LDADD=	-lpthread

MAN=

.include <bsd.prog.mk>
