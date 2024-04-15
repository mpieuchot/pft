#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/resource.h>

#include <pthread.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <errno.h>

extern int 	optind, opterr;
extern char    *optarg;

long 		bytes = 16384;
long 		sleepsec = 0;
long 		verbose = 0;
long 		forkcnt = 1;
long 		repeatcount = 1;
long 		cachelines = 1;
long 		do_bzero = 0;
long 		mypid;
int 		title = 0;

volatile int 	go, state[128];

struct timespec wall, wall_end, wall_start;
struct rusage 	ruse;
long 		faults;
long 		pages;
long 		gbyte;
double 		faults_per_sec;
double 		faults_per_sec_per_cpu;

#define perrorx(s) (perror(s), exit(1))
#define NBPP 16384

void           *test(void *);
void 		launch(void);

int
main(int argc, char *argv[])
{
	int 		i        , j, c, stat, er = 0;
	static char 	optstr[] = "b:c:f:g:r:s:vzHt";


	opterr = 1;
	while ((c = getopt(argc, argv, optstr)) != EOF)
		switch (c) {
	case 'g':
		bytes = atol(optarg) * 1024 * 1024 * 1024;
		break;
	case 'b':
		bytes = atol(optarg);
		break;
	case 'c':
		cachelines = atol(optarg);
	case 'f':
		forkcnt = atol(optarg);
		break;
	case 'r':
		repeatcount = atol(optarg);
		break;
	case 's':
		sleepsec = atol(optarg);
		break;
	case 'v':
		verbose++;
		break;
	case 'z':
		do_bzero++;
		break;
	case 'H':
		er++;
		break;
	case 't':
		title++;
		break;
	case '?':
		er = 1;
		break;
	}

	if (er) {
		printf("usage: %s %s\n", argv[0], optstr);
		exit(1);
	}
	pages = bytes * repeatcount / getpagesize();
	gbyte = bytes / (1024 * 1024 * 1024);
	bytes = bytes / forkcnt;

	clock_gettime(CLOCK_REALTIME, &wall_start);

	if (verbose)
		printf("Calculated pages=%ld pagesize=%d.\n", pages,
		    getpagesize());

	mypid = getpid();
	setpgid(0, mypid);

	for (i = 0; i < repeatcount; i++) {
		if (fork() == 0)
			launch();
		while (wait(&stat) > 0);
		}

		getrusage(RUSAGE_CHILDREN, &ruse);
	clock_gettime(CLOCK_REALTIME, &wall_end);
	wall.tv_sec = wall_end.tv_sec - wall_start.tv_sec;
	wall.tv_nsec = wall_end.tv_nsec - wall_start.tv_nsec;
	if (wall.tv_nsec < 0) {
		wall.tv_sec--;
		wall.tv_nsec += 1000000000;
	}
	if (wall.tv_nsec > 1000000000) {
		wall.tv_sec++;
		wall.tv_nsec -= 1000000000;
	}
	if (verbose)
		printf("Calculated faults=%ld. Real minor"
		    " faults=%ld, major faults=%ld\n", pages,
		    ruse.ru_minflt, ruse.ru_majflt);
	faults_per_sec = (double) pages / ((double) wall.tv_sec + (double) wall.tv_nsec / 1000000000.0);
	faults_per_sec_per_cpu = (double) pages / (
	    (double) (ruse.ru_utime.tv_sec + ruse.ru_stime.tv_sec) + ((double) (ruse.ru_utime.tv_usec + ruse.ru_stime.tv_usec) / 1000000.0));
	if (title)
		printf("  Gb Rep Thr CLine     User   System     Wall"
		       "    flt/cpu/s fault/wsec\n");
	 printf(" %3ld %3ld %3ld %5ld %4lld.%02llds %4lld.%02llds %4lld.%02llds"		"   %10.3f %10.3f\n",
	    gbyte, repeatcount, forkcnt, cachelines,
	    (long long)ruse.ru_utime.tv_sec,
	    (long long)ruse.ru_utime.tv_usec / 10000,
	    (long long)ruse.ru_stime.tv_sec,
	    (long long)ruse.ru_stime.tv_usec / 10000,
	    (long long)wall.tv_sec,
	    (long long)wall.tv_nsec / 10000000,
	    faults_per_sec_per_cpu, faults_per_sec);
	exit(0);
}

char           *
do_shm(long shmlen)
{
	char           *p;
	int 		shmid;

	printf("Try to allocate TOTAL shm segment of %ld bytes\n", shmlen);

	if ((shmid = shmget(IPC_PRIVATE, shmlen, SHM_R | SHM_W)) == -1)
		perrorx("shmget faiiled");

	p = (char *) shmat(shmid, (void *) 0, SHM_R | SHM_W);
	printf(" created, adr: 0x%lx\n", (long) p);
	printf(" attached\n");
	bzero(p, shmlen);
	printf(" zeroed\n");

	//if (shmctl(shmid, IPC_RMID, 0) == -1)
		//perrorx("shmctl failed");
	//printf(" deleted\n");

	return p;


}

void
launch()
{
	pthread_t 	ptid[128];
	int 		i, j;

	for (j = 0; j < forkcnt; j++)
		if (pthread_create(&ptid[j], NULL, test, (void *) (long) j) < 0)
			perrorx("pthread create");

	if (0)
		for (j = 0; j < forkcnt; j++)
			while (state[j] == 0);
		go = 1;
	if (0)
		for (j = 0; j < forkcnt; j++)
			while (state[j] == 1);
		for (j = 0; j < forkcnt; j++)
			pthread_join(ptid[j], NULL);
	exit(0);
}

void           *
test(void *arg)
{
	char           *p, *pe;
	long 		id;
	int 		cl;

	id = (long) arg;
	state[id] = 1;
	while (!go)
		;
	p = malloc(bytes);
	//p = do_shm(bytes);
	if (p == 0) {
		printf("malloc of %ld bytes failed.\n", bytes);
		exit(1);
	} else if (verbose)
		printf("malloc of %ld bytes succeeded\n", bytes);
	if (do_bzero)
		bzero(p, bytes);
	else {
		for (pe = p + bytes; p < pe; p += 16384)
			for (cl = 0; cl < cachelines; cl++)
				p[cl * 128] = 'r';
	}
	sleep(sleepsec);
	state[id] = 2;
	pthread_exit(0);
}
