#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

void handle(int sig){
    if(sig == SIGINT){
        printf("Caught SIGINT\n");
        exit(0);
    }
}

int main(int argc, char* argv[]){
    signal(SIGINT, handle);
    while (1)
        ;
}