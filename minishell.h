#ifndef MINISHELL_H
#define MINISHELL_H

#include <sys/types.h>

#define MAX_CMD_LEN     1024
#define MAX_ARGS        64
#define MAX_PIPE_CMDS   16
#define MAX_JOBS        32

typedef enum {
    JOB_RUNNING,
    JOB_STOPPED
} JobState;

typedef struct {
    int job_id;
    pid_t pid;
    JobState state;
    char cmd[MAX_CMD_LEN];
} Job;

extern pid_t fg_pid;
extern char fg_cmd[MAX_CMD_LEN];

void init_signals(void);
void add_job(pid_t pid, JobState state, const char *cmd);
void remove_job(pid_t pid);
void update_jobs(void);

int handle_builtin(char **args, int *last_status);
void execute_line(char *line, int *last_status);

#endif
