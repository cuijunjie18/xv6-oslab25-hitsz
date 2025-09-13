#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc,char *agrv[]){
    if (argc != 2){
        fprintf(2,"usage: sleep <n>\n");
        exit(1);
    }
    int time = atoi(agrv[1]);
    sleep(time);
    fprintf(1,"nothing happens for a little while\n");
    exit(0);
}