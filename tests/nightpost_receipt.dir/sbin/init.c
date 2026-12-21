/* Verify the shipping receipt codec after bcc compilation. Prefill the output
 * counts above the byte range so a partial store leaves a visible error. */
#include "../../../root/crt/print.h"
#include "../../../root/nightpost/records.h"

/* Decode into occupied storage and rank the result by the same path as reload. */
int main(void) {
  struct Receipt filed = {7301, 22, 1};
  unsigned char bytes[RECEIPT_BYTES];
  receipt_write(bytes, &filed);
  struct Receipt loaded = {9999, 0x12345678, 0x23456789};
  if (!receipt_read(&loaded, bytes) || loaded.code != 7301 ||
      loaded.on_time != 22 || loaded.recoveries != 1) {
    int observed[3] = {loaded.code, loaded.on_time, loaded.recoveries};
    printf("***FAIL nightpost receipt expected 7301/22/1, read %d/%d/%d\n", observed);
    return 1;
  }
  struct Ledger ledger = {0};
  if (!ledger_add(&ledger, &loaded) || receipt_score(ledger.best) != 22 * 100 + 12 * 25 - 25) {
    puts("***FAIL nightpost receipt did not retain its score after ranking\n");
    return 1;
  }
  puts("***PASS nightpost guest receipt\n");
  return 0;
}
