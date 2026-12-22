static int fork(void){return -1;} static int waitpid(int a,int*b,int c){return -1;} static int wait(int*b){return -1;} static int pipe(int*p){return -1;}
#define WIFEXITED(x) 1
#define WEXITSTATUS(x) 0
#define WIFSIGNALED(x) 0
#define WTERMSIG(x) 0
