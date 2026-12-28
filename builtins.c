#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include "minishell.h"

static Job job_list[MAX_JOBS];
static int job_count = 0;

void add_job(pid_t pid, JobState state, const char *cmd)
{
    if (job_count >= MAX_JOBS)
        return;

    job_list[job_count].job_id = job_count + 1;
    job_list[job_count].pid = pid;
    job_list[job_count].state = state;
    strncpy(job_list[job_count].cmd, cmd, MAX_CMD_LEN - 1);
    job_list[job_count].cmd[MAX_CMD_LEN - 1] = '\0';
    job_count++;
}

void remove_job(pid_t pid)
{
    for (int i = 0; i < job_count; i++)
    {
        if (job_list[i].pid == pid)
        {
            for (int j = i; j < job_count - 1; j++)
                job_list[j] = job_list[j + 1];
            job_count--;
            return;
        }
    }
}

void update_jobs(void)
{
    int status;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        remove_job(pid);
    }
}

int handle_builtin(char **args, int *last_status)
{
    if (args[0] == NULL)
        return 1;

    if (strcmp(args[0], "exit") == 0)
    {
        exit(*last_status);
    }
    else if (strcmp(args[0], "pwd") == 0)
    {
        char cwd[512];
        if (getcwd(cwd, sizeof(cwd)) != NULL)
        {
            printf("%s\n", cwd);
            *last_status = 0;
        }
        else
        {
            perror("pwd");
            *last_status = 1;
        }
        return 1;
    }
    else if (strcmp(args[0], "cd") == 0)
    {
        const char *target = args[1] ? args[1] : getenv("HOME");
        if (target == NULL || chdir(target) != 0)
        {
            perror("cd");
            *last_status = 1;
        }
        else
        {
            *last_status = 0;
        }
        return 1;
    }
    else if (strcmp(args[0], "jobs") == 0)
    {
        for (int i = 0; i < job_count; i++)
        {
            printf("[%d] %s\t(PID: %d)\t%s\n",
                   job_list[i].job_id,
                   job_list[i].state == JOB_RUNNING ? "Running" : "Stopped",
                   job_list[i].pid,
                   job_list[i].cmd);
        }
        *last_status = 0;
        return 1;
    }
    else if (strcmp(args[0], "fg") == 0)
    {
        if (job_count == 0)
        {
            fprintf(stderr, "fg: no current job\n");
            *last_status = 1;
            return 1;
        }
        Job job = job_list[job_count - 1];
        remove_job(job.pid);
        fg_pid = job.pid;
        strncpy(fg_cmd, job.cmd, MAX_CMD_LEN - 1);

        kill(-job.pid, SIGCONT);
        int status;
        waitpid(job.pid, &status, WUNTRACED);
        if (WIFEXITED(status))
            *last_status = WEXITSTATUS(status);
        fg_pid = 0;
        return 1;
    }
    else if (strcmp(args[0], "bg") == 0)
    {
        if (job_count == 0)
        {
            fprintf(stderr, "bg: no current job\n");
            *last_status = 1;
            return 1;
        }
        Job *job = &job_list[job_count - 1];
        job->state = JOB_RUNNING;
        kill(-job->pid, SIGCONT);
        printf("[%d] %s &\n", job->job_id, job->cmd);
        *last_status = 0;
        return 1;
    }

    return 0;
}
