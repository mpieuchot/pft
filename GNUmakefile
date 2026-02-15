PROG=	pft

DPADD=	${LIBDIR}
LDADD=	-lpthread


SRCS=	pft.c
OBJS=	${SRCS:.c=.o}
LIBDIR=	/usr/lib/x86_64-linux-gnu/
CFLAGS= -Wall -Wextra -I${DPADD}

all : ${PROG}

${PROG}: ${OBJS}
	${CC} ${LDADD} $^ -o $@

.o: %.c
	${CC} ${CFLAGS} -c $<

clean:
	rm -f ${OBJS} ${PROG}
