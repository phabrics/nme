/* Exercise the generic bus with synthetic cards. No guest firmware required. */
#include <tme/common.h>
#define TME_BUS_VERSION TME_X_VERSION(0, 0)
#include <tme/generic/bus.h>
#include <stdlib.h>

NME_ELEMENT_SUB_NEW_P(generic, bus);
static struct tme_element bus;
static unsigned int events, last;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

static int
observe(struct tme_bus_connection *peer, unsigned int signal)
{
  last = signal;
  events++;
  return TME_OK;
}

static struct tme_bus_connection *
attach(const char * const *args, int observer)
{
  struct tme_connection *side = NULL;
  struct tme_bus_connection *other = calloc(1, sizeof(*other));
  char *error = NULL;

  CHECK(other != NULL);
  CHECK(bus.tme_element_connections_new(&bus, args, &side, &error) == TME_OK);
  side->tme_connection_element = &bus;
  side->tme_connection_other = &other->tme_bus_connection;
  other->tme_bus_connection.tme_connection_other = side;
  other->tme_bus_connection.tme_connection_type = TME_CONNECTION_BUS_GENERIC;
  if (observer) other->tme_bus_signal = observe;
  CHECK(side->tme_connection_make(side, TME_CONNECTION_FULL) == TME_OK);
  return (struct tme_bus_connection *)side;
}

static void
drive(struct tme_bus_connection *card, unsigned int from, unsigned int level, unsigned int expected)
{
  unsigned int count = events;
  CHECK(card->tme_bus_signal(card, from | level) == TME_OK);
  if (!expected) {
    CHECK(events == count);
    return;
  }
  CHECK(events == count + 1);
  if (last != (expected | level)) {
    fprintf(stderr, "input %u, expected %u, received %u (flags %#x)\n",
            TME_BUS_SIGNAL_INDEX(from), TME_BUS_SIGNAL_INDEX(expected),
            TME_BUS_SIGNAL_INDEX(last), last ^ TME_BUS_SIGNAL_WHICH(last));
    exit(1);
  }
}

int
main(int argc, char **argv)
{
  const char *init[] = { "bus", "size", "4GB", "slot-addr", "0xf8000000", "slot-size", "32MB", "slot", "0", "slot", "1", "slot", "2", NULL };
  const char *monitor[] = { "board", "controller", NULL };
  const char *cg3[] = { "cgthree", "slot", "1", "offset", "0", "ipl", "7", "vector", "42", NULL };
  const char *lance[] = { "le", "ipl", "5", "slot", "0", "offset", "0xc00000", NULL };
  const char *shared[] = { "other", "ipl", "7", "slot", "0", "offset", "0x400000", NULL };
  const char *bare[] = { "bare", "slot", "2", "offset", "0", NULL };
  const char *onboard[] = { "obio", "addr", "0x1200", "ipl", "12", NULL };
  const char *invalid[] = { "bad", "slot", "0", "ipl", "256", NULL };
  struct tme_bus_connection *board, *fb, *le, *other, *raw, *obio;
  struct tme_connection *bad = NULL;
  unsigned int on = TME_BUS_SIGNAL_LEVEL_ASSERTED | TME_BUS_SIGNAL_EDGE;
  unsigned int off = TME_BUS_SIGNAL_LEVEL_NEGATED | TME_BUS_SIGNAL_EDGE;
  int vector;
  char *error = NULL;
#define IRQ(n) TME_BUS_SIGNAL_INT(n)
#define UNSPEC TME_BUS_SIGNAL_INT_UNSPEC
  tme_threads_init(argc > 1 ? NME_THREADS_ENABLE : 0);
  CHECK(NME_ELEMENT_SUB_NEW_SYM(generic, bus)(&bus, init, NULL, &error) == TME_OK);
  board = attach(monitor, 1);
  fb = attach(cg3, 0);
  le = attach(lance, 0);
  other = attach(shared, 0);
  raw = attach(bare, 0);
  obio = attach(onboard, 0);

  drive(fb, IRQ(5), on, IRQ(7));
  CHECK(board->tme_bus_intack(board, IRQ(7), &vector) == TME_OK && vector == 42);
  CHECK(board->tme_bus_intack(board, IRQ(5), &vector) == ENOENT);
  drive(le, UNSPEC, on, IRQ(5));
  drive(other, IRQ(4), on, 0);
  drive(fb, IRQ(5), off, 0);
  drive(other, IRQ(4), off, IRQ(7));
  drive(le, UNSPEC, off, IRQ(5));
  CHECK(board->tme_bus_intack(board, IRQ(7), &vector) == ENOENT);
  drive(fb, TME_BUS_SIGNAL_RESET, on, TME_BUS_SIGNAL_RESET);
  drive(fb, TME_BUS_SIGNAL_RESET, off, TME_BUS_SIGNAL_RESET);
  drive(raw, IRQ(5), on, IRQ(5));
  drive(raw, IRQ(5), off, IRQ(5));
  drive(obio, IRQ(10), on, IRQ(10));
  drive(obio, IRQ(10), off, IRQ(10));
  drive(obio, UNSPEC, on, IRQ(12));
  drive(obio, UNSPEC, off, IRQ(12));
  CHECK(bus.tme_element_connections_new(&bus, invalid, &bad, &error) == EINVAL);
  printf("PASS: %u bus edges, shared lines, interrupt acknowledge, slot and non-slot routing, IPL bounds\n", events);
  return 0;
}
