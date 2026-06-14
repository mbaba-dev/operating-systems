#include <stdio.h>
#include <lib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	int desc_count;
	int top_pid;
    int res;

    int ignored_pid = atoi(argv[1]);

    if (argc != 2)
    {
        printf("Usage: %s <ignored pid>\n", argv[0]);
        return 1;
    }

    res = descendants(ignored_pid, &top_pid, &desc_count);

    printf("max ammount of descendants:  %d\n", desc_count);
    printf("pid of the parent with the most descendants: %d\n", top_pid);
    
    return 0;
}
