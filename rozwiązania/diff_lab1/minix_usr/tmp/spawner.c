#include <stdio.h>
#include <stdlib.h>
#include <lib.h>
#include <unistd.h>

void spawn_children(int children, int generations)
{
	int i;

	if (generations <= 0) {
		sleep(1000);
		exit(0);
	}

	for (i = 0; i < children; ++i)
	{
		pid_t pid = fork();

		if (pid < 0) {
			printf("fork() failed. System may be out of resources.\n");
		}
		
		if (pid == 0) {
			spawn_children(children, generations - 1);
			
			exit(0);
		}
	}

	sleep(1000);
	exit(0);
}

int main(int argc, char** argv)
{
	int children = atoi(argv[1]);
	int generations = atoi(argv[2]);
	
	if (argc != 3)
	{
		printf("Usage: %s <children> <generations> &\n", argv[0]);
		return 1;
	}

	spawn_children(children, generations);

	return 0;
}