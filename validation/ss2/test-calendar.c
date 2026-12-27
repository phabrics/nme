/* Register-level tests for the MK48T02 and MK48T59 with a Sun year base. */
#include <tme/common.h>
#include <tme/generic/bus-device.h>
#include <time.h>
#include <stdlib.h>

static int fixed;
static time_t sample;
static time_t
sample_time(time_t *out)
{
  if (!fixed) return time(out);
  if (out) *out = sample;
  return sample;
}

#define time sample_time
#include <ic/mk48txx.c>
#undef time

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #expr); exit(1); } } while (0)
static int
access_byte(struct tme_mk48txx *rtc, unsigned int reg, int write, tme_uint8_t *value)
{
  struct tme_bus_cycle cycle = {0};
  cycle.tme_bus_cycle_address = reg - TME_MK48TXX_REG_FIRST(rtc->tme_mk48txx_part);
  cycle.tme_bus_cycle_type = write ? TME_BUS_CYCLE_WRITE : TME_BUS_CYCLE_READ;
  cycle.tme_bus_cycle_buffer = value;
  cycle.tme_bus_cycle_lane_routing = tme_mk48txx_router;
  cycle.tme_bus_cycle_buffer_increment = 1;
  cycle.tme_bus_cycle_size = 1;
  cycle.tme_bus_cycle_port = TME_BUS_CYCLE_PORT(0, TME_BUS8_LOG2);
  return _tme_mk48txx_bus_cycle(rtc, &cycle);
}

static int
read_reg(struct tme_mk48txx *rtc, unsigned int reg)
{
  tme_uint8_t value = 0;
  CHECK(access_byte(rtc, reg, 0, &value) == TME_OK);
  return value;
}

static void
write_reg(struct tme_mk48txx *rtc, unsigned int reg, tme_uint8_t value)
{
  CHECK(access_byte(rtc, reg, 1, &value) == TME_OK);
}

static int
bcd(int value)
{
  return (value / 10) * 16 + value % 10;
}

static void
check_sample(struct tme_mk48txx *rtc, struct tm expected)
{
  CHECK(read_reg(rtc, TME_MK48TXX_REG_YEAR) == bcd(expected.tm_year + 1900 - 1968));
  CHECK(read_reg(rtc, TME_MK48TXX_REG_MON) == bcd(expected.tm_mon + 1));
  CHECK(read_reg(rtc, TME_MK48TXX_REG_DAY) == bcd(expected.tm_mday));
  CHECK(read_reg(rtc, TME_MK48TXX_REG_WDAY) == expected.tm_wday + 1);
  CHECK(read_reg(rtc, TME_MK48TXX_REG_HOUR) == bcd(expected.tm_hour));
  CHECK(read_reg(rtc, TME_MK48TXX_REG_MIN) == bcd(expected.tm_min));
  CHECK(read_reg(rtc, TME_MK48TXX_REG_SEC) == bcd(expected.tm_sec));
}

static void
check_part(unsigned int part, const char *name)
{
  struct tme_mk48txx_socket socket = { TME_MK48TXX_SOCKET_0, 0, 0, 1968 };
  struct tme_element element = {0};
  const char *args[] = { name, NULL };
  struct tme_mk48txx *rtc;
  char *error = NULL;
  time_t start, end;
  int day;
  tme_uint8_t value;

  CHECK(_tme_mk48txx_new(&element, args, &socket, &error, part) == TME_OK);
  rtc = element.tme_element_private;
  fixed = 0;
  do {
    start = time(NULL);
    write_reg(rtc, TME_MK48TXX_REG_CSR, TME_MK48TXX_CSR_READ);
    end = time(NULL);
    if (start != end) write_reg(rtc, TME_MK48TXX_REG_CSR, 0);
  } while (start != end);
  printf("%s UTC year %d, day of week %d. RTC year +1968 0x%02x, day of week %d\n",
         name, gmtime(&start)->tm_year + 1900, gmtime(&start)->tm_wday + 1,
         read_reg(rtc, TME_MK48TXX_REG_YEAR), read_reg(rtc, TME_MK48TXX_REG_WDAY));
  check_sample(rtc, *gmtime(&start));
  write_reg(rtc, TME_MK48TXX_REG_CSR, 0);
  fixed = 1;
  /* Start on Sunday, 25 February 2024. Include leap day and March 1. */
  for (day = 0; day < 8; day++) {
    sample = 1708819200 + day * 86400 + 86399;
    start = sample;
    write_reg(rtc, TME_MK48TXX_REG_CSR, TME_MK48TXX_CSR_READ);
    sample++;
    check_sample(rtc, *gmtime(&start));
    write_reg(rtc, TME_MK48TXX_REG_CSR, 0);
    check_sample(rtc, *gmtime(&sample));
  }

  /* The write bit also inhibits the refresh. */
  write_reg(rtc, TME_MK48TXX_REG_CSR, TME_MK48TXX_CSR_WRITE);
  write_reg(rtc, TME_MK48TXX_REG_MIN, 0x23);
  sample = 1735689600;
  CHECK(read_reg(rtc, TME_MK48TXX_REG_MIN) == 0x23);
  write_reg(rtc, TME_MK48TXX_REG_CSR, 0);
  check_sample(rtc, *gmtime(&sample));
  sample = (time_t) -1;
  CHECK(access_byte(rtc, TME_MK48TXX_REG_SEC, 0, &value) == EIO);
  sample = 1735689599;
  check_sample(rtc, *gmtime(&sample));
  sample++;
  check_sample(rtc, *gmtime(&sample));
  puts("PASS: UTC, all weekdays, leap day, year rollover, latches and clock failure recovery");
}

int
main(int argc, char **argv)
{
  tme_threads_init(argc > 1 ? NME_THREADS_ENABLE : 0);
  tme_thread_enter(NULL);
  check_part(TME_MK48TXX_PART_02, "MK48T02");
  check_part(TME_MK48TXX_PART_59, "MK48T59");
  return 0;
}
