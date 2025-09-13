#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define READ_END	0
#define WRITE_END	1

int main()
{
    int f2s[2];
    int s2f[2];
    pipe(f2s);
    pipe(s2f);
    if (fork()){
        int pid = getpid();
        int from_pid = 0;
        close(f2s[READ_END]);
        close(s2f[WRITE_END]);
        write(f2s[WRITE_END],&pid,sizeof(int));
        read(s2f[READ_END],&from_pid,sizeof(int));
        fprintf(1,"%d: received pong from pid %d\n",pid,from_pid);
        close(s2f[READ_END]);
        close(f2s[WRITE_END]);
    }else{
        int pid = getpid();
        int from_pid = 0;
        close(s2f[READ_END]);
        close(f2s[WRITE_END]);
        read(f2s[READ_END],&from_pid,sizeof(int));
        fprintf(1,"%d: received ping from pid %d\n",pid,from_pid);
        write(s2f[WRITE_END],&pid,sizeof(int));
        close(f2s[READ_END]);
        close(s2f[WRITE_END]);
    }
    exit(0);
}