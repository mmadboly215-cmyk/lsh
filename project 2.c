/***************************************************************************//**
  @file        main.c
  @author      Stephen Brennan (Extended for Project 2)
  @date        Thursday,  8 January 2015
  @brief       LSH (Libstephen SHell) עם פקודות מובנות מורחבות
*******************************************************************************/

#include <sys/wait.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* --- إعدادات ومصفوفات ميزة الـ History --- */
#define HISTORY_MAX_SIZE 100
char *history_log[HISTORY_MAX_SIZE];
int history_count = 0;

/**
   @brief إضافة أمر جديد إلى سجل الـ history.
 */
void add_to_history(const char *line)
{
  if (line == NULL || strlen(line) == 0) {
    return;
  }

  // إذا امتلأ السجل، نقوم بحذف أقدم أمر وإزاحة الباقي للأعلى
  if (history_count >= HISTORY_MAX_SIZE) {
    free(history_log[0]);
    for (int i = 1; i < HISTORY_MAX_SIZE; i++) {
      history_log[i - 1] = history_log[i];
    }
    history_count = HISTORY_MAX_SIZE - 1;
  }

  // نسخ السطر وتخزينه
  history_log[history_count] = strdup(line);
  history_count++;
}


/*
  الإعلانات (Declarations) الخاصة بالدوال المدمجة (Builtin Shell Commands):
 */
int lsh_cd(char **args);
int lsh_help(char **args);
int lsh_exit(char **args);
int lsh_pwd(char **args);
int lsh_echo(char **args);
int lsh_history(char **args);
int lsh_env(char **args);

/*
  جدول الأوامر المدمجة والدوال المقابلة لها (Parallel Arrays).
 */
char *builtin_str[] = {
  "cd",
  "help",
  "exit",
  "pwd",
  "echo",
  "history",
  "env"
};

int (*builtin_func[]) (char **) = {
  &lsh_cd,
  &lsh_help,
  &lsh_exit,
  &lsh_pwd,
  &lsh_echo,
  &lsh_history,
  &lsh_env
};

int lsh_num_builtins() {
  return sizeof(builtin_str) / sizeof(char *);
}

/*
  إعداد وتطبيق الدوال المدمجة (Builtin Functions):
*/

/**
   @brief تغيير المجلد الحالي (cd).
 */
int lsh_cd(char **args)
{
  if (args[1] == NULL) {
    fprintf(stderr, "lsh: expected argument to \"cd\"\n");
  } else {
    if (chdir(args[1]) != 0) {
      perror("lsh");
    }
  }
  return 1;
}

/**
   @brief طباعة دليل المساعدة (help).
 */
int lsh_help(char **args)
{
  int i;
  printf("Stephen Brennan's LSH\n");
  printf("Type program names and arguments, and hit enter.\n");
  printf("The following are built in:\n");

  for (i = 0; i < lsh_num_builtins(); i++) {
    printf("  %s\n", builtin_str[i]);
  }

  printf("Use the man command for information on other programs.\n");
  return 1;
}

/**
   @brief الخروج من الشل وتنظيف الذاكرة (exit).
 */
int lsh_exit(char **args)
{
  // تنظيف ذاكرة الـ history لتجنب تسريب الذاكرة (Memory Leaks)
  for (int i = 0; i < history_count; i++) {
    free(history_log[i]);
  }
  return 0;
}

/**
   @brief طباعة المسار الحالي (pwd).
 */
int lsh_pwd(char **args)
{
  char cwd[1024];
  if (getcwd(cwd, sizeof(cwd)) != NULL) {
    printf("%s\n", cwd);
  } else {
    perror("lsh: pwd");
  }
  return 1;
}

/**
   @brief طباعة المدخلات (echo).
 */
int lsh_echo(char **args)
{
  int i = 1;
  while (args[i] != NULL) {
    printf("%s", args[i]);
    if (args[i + 1] != NULL) {
      printf(" ");
    }
    i++;
  }
  printf("\n");
  return 1;
}

/**
   @brief عرض سجل الأوامر السابقة مرقمة (history).
 */
int lsh_history(char **args)
{
  for (int i = 0; i < history_count; i++) {
    printf(" %d  %s\n", i + 1, history_log[i]);
  }
  return 1;
}

/**
   @brief طباعة كافة متغيرات البيئة الحالية (env).
 */
int lsh_env(char **args)
{
  extern char **environ;
  int i = 0;
  while (environ[i] != NULL) {
    printf("%s\n", environ[i]);
    i++;
  }
  return 1;
}

/**
   @brief تشغيل برنامج خارجي باستخدام fork و execvp.
 */
int lsh_launch(char **args)
{
  pid_t pid;
  int status;

  pid = fork();
  if (pid == 0) {
    // Child process
    if (execvp(args[0], args) == -1) {
      perror("lsh");
    }
    exit(EXIT_FAILURE);
  } else if (pid < 0) {
    // Error forking
    perror("lsh");
  } else {
    // Parent process
    do {
      waitpid(pid, &status, WUNTRACED);
    } while (!WIFEXITED(status) && !WIFSIGNALED(status));
  }

  return 1;
}

/**
   @brief التحقق مما إذا كان الأمر مدمجًا أم برنامجًا خارجيًا وتنفيذه.
 */
int lsh_execute(char **args)
{
  int i;

  if (args[0] == NULL) {
    // An empty command was entered.
    return 1;
  }

  for (i = 0; i < lsh_num_builtins(); i++) {
    if (strcmp(args[0], builtin_str[i]) == 0) {
      return (*builtin_func[i])(args);
    }
  }

  return lsh_launch(args);
}

/**
   @brief قراءة سطر المدخلات من المستخدم.
 */
char *lsh_read_line(void)
{
#ifdef LSH_USE_STD_GETLINE
  char *line = NULL;
  ssize_t bufsize = 0; 
  if (getline(&line, &bufsize, stdin) == -1) {
    if (feof(stdin)) {
      exit(EXIT_SUCCESS);  
    } else  {
      perror("lsh: getline\n");
      exit(EXIT_FAILURE);
    }
  }
  return line;
#else
#define LSH_RL_BUFSIZE 1024
  int bufsize = LSH_RL_BUFSIZE;
  int position = 0;
  char *buffer = malloc(sizeof(char) * bufsize);
  int c;

  if (!buffer) {
    fprintf(stderr, "lsh: allocation error\n");
    exit(EXIT_FAILURE);
  }

  while (1) {
    c = getchar();

    if (c == EOF) {
      exit(EXIT_SUCCESS);
    } else if (c == '\n') {
      buffer[position] = '\0';
      return buffer;
    } else {
      buffer[position] = c;
    }
    position++;

    if (position >= bufsize) {
      bufsize += LSH_RL_BUFSIZE;
      buffer = realloc(buffer, bufsize);
      if (!buffer) {
        fprintf(stderr, "lsh: allocation error\n");
        exit(EXIT_FAILURE);
      }
    }
  }
#endif
}

#define LSH_TOK_BUFSIZE 64
#define LSH_TOK_DELIM " \t\r\n\a"
/**
   @brief تقسيم السطر إلى كلمات (Tokens).
 */
char **lsh_split_line(char *line)
{
  int bufsize = LSH_TOK_BUFSIZE, position = 0;
  char **tokens = malloc(bufsize * sizeof(char*));
  char *token, **tokens_backup;

  if (!tokens) {
    fprintf(stderr, "lsh: allocation error\n");
    exit(EXIT_FAILURE);
  }

  token = strtok(line, LSH_TOK_DELIM);
  while (token != NULL) {
    tokens[position] = token;
    position++;

    if (position >= bufsize) {
      bufsize += LSH_TOK_BUFSIZE;
      tokens_backup = tokens;
      tokens = realloc(tokens, bufsize * sizeof(char*));
      if (!tokens) {
        free(tokens_backup);
        fprintf(stderr, "lsh: allocation error\n");
        exit(EXIT_FAILURE);
      }
    }

    token = strtok(NULL, LSH_TOK_DELIM);
  }
  tokens[position] = NULL;
  return tokens;
}

/**
   @brief الدورة الأساسية لاستقبال المدخلات وتنفيذها.
 */
void lsh_loop(void)
{
  char *line;
  char **args;
  int status;

  do {
    printf("> ");
    line = lsh_read_line();
    
    // حفظ السطر الأصلي في الـ History قبل عملية التقسيم (Tokenization)
    add_to_history(line);

    args = lsh_split_line(line);
    status = lsh_execute(args);

    free(line);
    free(args);
  } while (status);
}

/**
   @brief نقطة الانطلاق الرئيسية للبرنامج.
 */
int main(int argc, char **argv)
{
  // تشغيل دورة الشل الأساسية
  lsh_loop();

  return EXIT_SUCCESS;
}