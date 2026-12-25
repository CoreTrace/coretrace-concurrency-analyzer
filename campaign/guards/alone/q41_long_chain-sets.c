// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
struct link { void* next; };
static struct Task task;
static struct link a, b, c, d, e, f, g, h, i, j;
static pthread_t spare;
static int shared;
void show(struct link* last);
void other(void);
static void* idle(void* x) { return x; }
static void* writer(void* x) { other(); shared += 1; return x; }
int main(void)
{
    a.next = &task; b.next = &a; c.next = &b; d.next = &c; e.next = &d;
    f.next = &e; g.next = &f; h.next = &g; i.next = &h; j.next = &i;
    show(&j);
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
