/*
 * SPDX-License-Identifier: GPL-2.0
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/resource.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

unsigned long	kbytes = 16;
long 		sleepsec = 0;
long 		verbose = 0;
long 		thrcnt = 1;
long 		repeatcount = 1;
long 		cachelines = 1;
long 		do_bzero = 0;
long 		mypid;
int 		title = 0;

volatile int 	go, state[128];

struct timespec wall, wall_end, wall_start;
struct rusage 	ruse;
long 		faults;
unsigned long	pages;
long 		gbyte;
double 		faults_per_sec;
double 		faults_per_sec_per_cpu;

void           *test(void *);
void 		launch(void);

void
usage(char *progname)
{
	fprintf(stderr, "usage: %s [-vzt] [-k|m|g size] [-f count] [-r number] "
	    "[-s sec] \n", progname);
	exit(1);
}

int
main(int argc, char *argv[])
{
	int 		i, c, stat;

	while ((c = getopt(argc, argv, "c:f:g:k:m:r:s:vzt")) != -1) {
		switch (c) {
		case 'k':
			kbytes = atol(optarg);
			break;
		case 'm':
			kbytes = atol(optarg) * 1024;
			break;
		case 'g':
			kbytes = atol(optarg) * 1024 * 1024;
			break;
		case 'c':
			cachelines = atol(optarg);
			break;
		case 'f':
			thrcnt = atol(optarg);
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
		case 't':
			title++;
			break;
		default:
			usage(argv[0]);
		}
	}

	pages = kbytes * repeatcount / (getpagesize() / 1024);
	gbyte = kbytes / (1024 * 1024);
	kbytes = kbytes / thrcnt;

	clock_gettime(CLOCK_REALTIME, &wall_start);

	if (verbose)
		printf("Calculated pages=%lu pagesize=%d.\n", pages,
		    getpagesize());

	mypid = getpid();
	setpgid(0, mypid);

	for (i = 0; i < repeatcount; i++) {
		if (fork() == 0)
			launch();
		while (wait(&stat) > 0)
			;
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
		       "    flt/cpu/s  fault/wsec\n");
	 printf(" %3ld %3ld %3ld %5ld %4lld.%02llds %4lld.%02llds %4lld.%02llds"		"  %10.3f  %10.3f\n",
	    gbyte, repeatcount, thrcnt, cachelines,
	    (long long)ruse.ru_utime.tv_sec,
	    (long long)ruse.ru_utime.tv_usec / 10000,
	    (long long)ruse.ru_stime.tv_sec,
	    (long long)ruse.ru_stime.tv_usec / 10000,
	    (long long)wall.tv_sec,
	    (long long)wall.tv_nsec / 10000000,
	    faults_per_sec_per_cpu, faults_per_sec);
	exit(0);
}

void
launch(void)
{
	pthread_t 	ptid[128];
	int 		j;

	for (j = 0; j < thrcnt; j++)
		if (pthread_create(&ptid[j], NULL, test, (void *) (long) j) < 0)
			errx(1, "pthread create");

	if (0)
		for (j = 0; j < thrcnt; j++)
			while (state[j] == 0)
				;
	go = 1;
	if (0)
		for (j = 0; j < thrcnt; j++)
			while (state[j] == 1);
	for (j = 0; j < thrcnt; j++)
		pthread_join(ptid[j], NULL);
	exit(0);
}

void           *
test(void *arg)
{
	char           *p, *pe;
	long 		id;
	int 		cl;
	unsigned long	bytes = kbytes * 1024;

	id = (long) arg;
	state[id] = 1;
	while (!go)
		;
	p = mmap(0, bytes, PROT_READ|PROT_WRITE, MAP_ANON|MAP_PRIVATE, -1, 0);
	if (p == MAP_FAILED) {
		printf("mmap of %lu Kbytes failed.\n", kbytes);
		exit(1);
	} else if (verbose)
		printf("mmap of %lu Kbytes succeeded\n", kbytes);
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
