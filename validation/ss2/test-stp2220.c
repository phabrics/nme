/* A CG3 must still signal SBus interrupt 5 on Ultra 1. */
#include <ic/stp22xx/stp222x-main.c>
#include <machine/sun/sun-fb.h>
#include <tme/machine/sun.h>
int main(void)
{
  static struct tme_stp222x bridge;
  struct tme_element card = {0};
  struct tme_bus_connection connection = {0};
  const char *args[] = { "cgthree", NULL };
  char *error = NULL;
  struct tme_sunfb *fb;
  unsigned int slot, idi;
  tme_threads_init(0);
  card.tme_element_args = (char **)args;
  if (tme_sun_cgthree(&card, args, &error) != TME_OK) return 1;
  fb = card.tme_element_private;
  if (fb->tme_sunfb_bus_signal_int != TME_BUS_SIGNAL_INT(5)) return 2;
  bridge.tme_stp222x_is_2220 = TRUE;
  for (slot = 0; slot < TME_STP2220_SLOTS_CARD; slot++) {
    connection.tme_bus_connection.tme_connection_id = (slot << 1);
    idi = _tme_stp222x_io_idi(&bridge, &connection, fb->tme_sunfb_bus_signal_int);
    printf("STP2220 slot %u, SBus 5, IDI %u\n", slot, idi);
    if (idi != TME_STP2220_IDI_CARD(slot, 5)) return 3;
  }
  return 0;
}
