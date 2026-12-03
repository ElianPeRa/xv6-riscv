#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define BIG    8192    // large record: about 3 filewrite chunks
#define SMALL  16
#define NBIG   10      // per process (xv6 max file size is 268 KB)
#define NSMALL 200

static char buf[BIG];  // static: xv6's user stack is only 4 KB

// Child: open the file with O_APPEND and write n records of 'size' bytes of ch.
static void
appender(char *path, char ch, int size, int n)
{
  int fd = open(path, O_WRONLY | O_APPEND);
  if(fd < 0)
    exit(1);
  memset(buf, ch, size);
  for(int i = 0; i < n; i++)
    if(write(fd, buf, size) != size)
      exit(1);
  close(fd);
  exit(0);
}

// Walk the file record by record. A record that starts with 'A' or 'B'
// must be BIG bytes of that letter; one starting with 's' must be SMALL
// bytes of 's'. Anything else means a record was split.
static int
check(char *path, int counts[3])
{
  int fd = open(path, O_RDONLY);
  if(fd < 0)
    return -1;
  int pos = 0;
  char c;
  while(read(fd, &c, 1) == 1){
    int idx = (c == 'A') ? 0 : (c == 'B') ? 1 : (c == 's') ? 2 : -1;
    if(idx < 0){
      printf("  bad byte '%c' at offset %d\n", c, pos);
      close(fd);
      return -1;
    }
    int size = (c == 's') ? SMALL : BIG;
    int got = 1;
    while(got < size){
      int r = read(fd, buf, size - got);
      if(r <= 0){
        printf("  record at %d is short\n", pos);
        close(fd);
        return -1;
      }
      for(int j = 0; j < r; j++){
        if(buf[j] != c){
          printf("  record '%c' at offset %d split at offset %d\n",
                 c, pos, pos + got + j);
          close(fd);
          return -1;
        }
      }
      got += r;
    }
    counts[idx]++;
    pos += size;
  }
  close(fd);
  return 0;
}

static int
run(char *name, char c1, int s1, int n1, char c2, int s2, int n2)
{
  char *path = "apt_file";
  int counts[3] = {0, 0, 0};
  int st1, st2;

  printf("test %s: ", name);
  int fd = open(path, O_CREATE | O_TRUNC | O_WRONLY);
  close(fd);
  if(fork() == 0) appender(path, c1, s1, n1);
  if(fork() == 0) appender(path, c2, s2, n2);
  wait(&st1);
  wait(&st2);
  if(st1 != 0 || st2 != 0){
    printf("FAIL (a writer failed)\n");
    return 1;
  }
  if(check(path, counts) < 0){
    printf("FAIL\n");
    unlink(path);
    return 1;
  }
  int want[3] = {0, 0, 0};
  want[c1 == 'A' ? 0 : c1 == 'B' ? 1 : 2] += n1;
  want[c2 == 'A' ? 0 : c2 == 'B' ? 1 : 2] += n2;
  if(counts[0] != want[0] || counts[1] != want[1] || counts[2] != want[2]){
    printf("FAIL (counts %d %d %d)\n", counts[0], counts[1], counts[2]);
    unlink(path);
    return 1;
  }
  printf("OK\n");
  unlink(path);
  return 0;
}

int
main(void)
{
  int fails = 0;
  fails += run("big_big",   'A', BIG, NBIG, 'B', BIG,   NBIG);
  fails += run("big_small", 'A', BIG, NBIG, 's', SMALL, NSMALL);
  if(fails == 0)
    printf("appendtest: ALL TESTS PASSED\n");
  else
    printf("appendtest: %d FAILURE(S)\n", fails);
  exit(fails != 0);
}
