#include <stdio.h>
#include <lib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	int descendants;
	int top_pid;
    int res;

    int A = atoi(argv[1]);
    int B = atoi(argv[2]);

    if (argc != 3)
    {
        printf("Usage: %s <A> <B>\n", argv[0]);
        return 1;
    }

    res = generat3(A, B, &top_pid, &descendants);

    printf("max ammount of descendants in 3 generations:  %d\n", descendants);
    printf("pid of the parent with the most descendants in 3 generations: %d\n", top_pid);
    
    return 0;
}
