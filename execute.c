#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include "minishell.h"

static void expand_variables(char **args, int last_status)
{
    static char status_buf[16];
    static char pid_buf[16];

    for (int i = 0; args[i] != NULL; i++)
    {
        if (strcmp(args[i], "$?") == 0)
        {
            snprintf(status_buf, sizeof(status_buf), "%d", last_status);
            args[i] = status_buf;
        }
        else if (strcmp(args[i], "$$") == 0)
        {
            snprintf(pid_buf, sizeof(pid_buf), "%d", getpid());
            args[i] = pid_buf;
        }
        else if (args[i][0] == '$' && strlen(args[i]) > 1)
        {
            char *val = getenv(args[i] + 1);
            args[i] = val ? val : "";
        }
    }
}

static int parse_args(char *cmd, char **args)
{
    int argc = 0;
    char *token = strtok(cmd, " \t");
    while (token != NULL && argc < MAX_ARGS - 1)
    {
        args[argc++] = token;
        token = strtok(NULL, " \t");
    }
    args[argc] = NULL;
    return argc;
}

static void execute_pipeline(char *cmds[], int num_cmds, int *last_status)
{
    int in_fd = STDIN_FILENO;
    int pipefd[2];
    pid_t pids[MAX_PIPE_CMDS];

    for (int i = 0; i < num_cmds; i++)
    {
        char *args[MAX_ARGS];
        parse_args(cmds[i], args);
        expand_variables(args, *last_status);

        if (i < num_cmds - 1)
        {
            if (pipe(pipefd) < 0)
            {
                perror("pipe");
                return;
            }
        }

        pids[i] = fork();
        if (pids[i] == 0)
        {
            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            if (in_fd != STDIN_FILENO)
            {
                dup2(in_fd, STDIN_FILENO);
                close(in_fd);
            }
            if (i < num_cmds - 1)
            {
                close(pipefd[0]);
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[1]);
            }

            execvp(args[0], args);
            perror(args[0]);
            exit(127);
        }

        if (in_fd != STDIN_FILENO)
            close(in_fd);
        if (i < num_cmds - 1)
        {
            close(pipefd[1]);
            in_fd = pipefd[0];
        }
    }

    int status;
    for (int i = 0; i < num_cmds; i++)
    {
        waitpid(pids[i], &status, 0);
        if (i == num_cmds - 1 && WIFEXITED(status))
            *last_status = WEXITSTATUS(status);
    }
}

void execute_line(char *line, int *last_status)
{
    char raw_copy[MAX_CMD_LEN];
    strncpy(raw_copy, line, MAX_CMD_LEN - 1);
    raw_copy[MAX_CMD_LEN - 1] = '\0';

    /* Check if command contains pipes */
    if (strchr(line, '|') != NULL)
    {
        char *cmds[MAX_PIPE_CMDS];
        int num_cmds = 0;
        char *segment = strtok(line, "|");
        while (segment != NULL && num_cmds < MAX_PIPE_CMDS)
        {
            cmds[num_cmds++] = segment;
            segment = strtok(NULL, "|");
        }
        execute_pipeline(cmds, num_cmds, last_status);
        return;
    }

    char *args[MAX_ARGS];
    int argc = parse_args(line, args);
    if (argc == 0)
        return;

    expand_variables(args, *last_status);

    /* Check for background operator '&' */
    int background = 0;
    if (strcmp(args[argc - 1], "&") == 0)
    {
        background = 1;
        args[argc - 1] = NULL;
    }

    if (handle_builtin(args, last_status))
        return;

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        *last_status = 1;
        return;
    }
    else if (pid == 0)
    {
        setpgid(0, 0);
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        execvp(args[0], args);
        perror(args[0]);
        exit(127);
    }
    else
    {
        setpgid(pid, pid);
        if (background)
        {
            add_job(pid, JOB_RUNNING, raw_copy);
            printf("[BG] PID %d\n", pid);
        }
        else
        {
            fg_pid = pid;
            strncpy(fg_cmd, raw_copy, MAX_CMD_LEN - 1);

            int status;
            waitpid(pid, &status, WUNTRACED);
            if (WIFEXITED(status))
                *last_status = WEXITSTATUS(status);
            fg_pid = 0;
        }
    }
}
