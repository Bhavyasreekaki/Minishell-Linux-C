#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include "minishell.h"

pid_t fg_pid = 0;
char fg_cmd[MAX_CMD_LEN] = "";

static void sigint_handler(int sig)
{
    (void)sig;
    if (fg_pid > 0)
    {
        kill(-fg_pid, SIGINT);
    }
    write(STDOUT_FILENO, "\n", 1);
}

static void sigtstp_handler(int sig)
{
    (void)sig;
    if (fg_pid > 0)
    {
        kill(-fg_pid, SIGTSTP);
        add_job(fg_pid, JOB_STOPPED, fg_cmd);
        write(STDOUT_FILENO, "\n[Stopped]\n", 11);
        fg_pid = 0;
    }
}

void init_signals(void)
{
    struct sigaction sa_int = {0};
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);

    struct sigaction sa_tstp = {0};
    sa_tstp.sa_handler = sigtstp_handler;
    sigemptyset(&sa_tstp.sa_mask);
    sa_tstp.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &sa_tstp, NULL);
}

int main(void)
{
    char line[MAX_CMD_LEN];
    char cwd[512];
    int last_status = 0;

    init_signals();

    while (1)
    {
        update_jobs();

        if (getcwd(cwd, sizeof(cwd)) != NULL)
            printf("minishell:%s$ ", cwd);
        else
            printf("minishell$ ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            printf("\n");
            break;
        }

        line[strcspn(line, "\n")] = '\0';
        if (strlen(line) == 0)
            continue;

        execute_line(line, &last_status);
    }

    return 0;
}
