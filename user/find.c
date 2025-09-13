#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

char *fmtname(char *path) {
  static char buf[DIRSIZ + 1];
  char *p;

  // Find first character after last slash.
  for (p = path + strlen(path); p >= path && *p != '/'; p--)
    ;
  p++;

  // Return blank-padded name.
  if (strlen(p) >= DIRSIZ) return p;
  memmove(buf, p, strlen(p));
  //   memset(buf + strlen(p), ' ', DIRSIZ - strlen(p)); // 不用空格填充，否则比较就不对了
  memset(buf + strlen(p), '\0', DIRSIZ - strlen(p));
  return buf;
}

int check(char *path,char *filename){
    // 特殊目录 ./ ../ 不递归 
    // fprintf(1, "%s,%d\n",fmtname(path),strcmp(fmtname(path),"."));
    if (strcmp(fmtname(path),".") == 0) return 0;
    if (strcmp(fmtname(path),"..") == 0) return 0;

    struct stat st;
    if(stat(path, &st) < 0){
        fprintf(2, "find: cannot stat %s\n", path);
        return 0;
    }

    switch(st.type){
    case T_FILE:
        if (strcmp(fmtname(path),filename) == 0){
            write(1,path,strlen(path));
            write(1,"\n",1);
        }
        return 0;
    case T_DIR: // 文件夹也要判断
        if (strcmp(fmtname(path),filename) == 0){
            write(1,path,strlen(path));
            write(1,"\n",1);
        }
        return 1;
    default:
        return 0; // device：3，设备不处理
    }
}

void find(char *path,char *filename)
{
    // fprintf(1,"Now search in dir: %s\n",path);
    char buf[512], *p;
    int fd;
    struct dirent de;
    struct stat st;

    if((fd = open(path, 0)) < 0){
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }

    if(fstat(fd, &st) < 0){
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    if (st.type == T_FILE){
        fprintf(2, "Path should be dir,but %s is file!\n",path);
        exit(1);
    }

    // 遍历当前目录下的文件
    strcpy(buf, path);
    p = buf + strlen(buf);
    *p++ = '/';
    while(read(fd, &de, sizeof(de)) == sizeof(de)){
        if(de.inum == 0) continue;
        memmove(p, de.name, DIRSIZ);
        p[DIRSIZ] = 0;
        // fprintf(1, "%s 123\n",fmtname(buf));
        if (check(buf,filename)) find(buf,filename); // 递归目录
    }

    close(fd);
}

int main(int argc,char *argv[])
{
    if (argc < 3){
        fprintf(2,"usage: find <dir> <filename>\n");
        exit(1);
    }
    find(argv[1],argv[2]);
    exit(0);
}