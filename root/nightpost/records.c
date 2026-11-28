#include "records.h"
#include "run.h"

#define VALUE_ON_TIME 100
#define VALUE_LATE 25
#define RECOVERY_COST 25
#define RECEIPT_PAYLOAD 6
#define BYTE_MASK 0xFFu

/* The quota stays fixed across codes, so the ledger can compare their scores. */
static int total_mail(void) {
  int total = 0;
  for (int leg = 0; leg < RUN_LEGS; ++leg) total += run_leg_mail(leg);
  return total;
}

/* Every successful delivery contributes, and a recovery spends part of the score. */
int receipt_score(const struct Receipt *receipt) {
  int late = total_mail() - receipt->on_time;
  int score = receipt->on_time * VALUE_ON_TIME + late * VALUE_LATE -
              receipt->recoveries * RECOVERY_COST;
  return score > 0 ? score : 0;
}

/* Sort by score, then punctuality and number of recoveries. Break ties by code. */
static int outranks(const struct Receipt *a, const struct Receipt *b) {
  int score_a = receipt_score(a);
  int score_b = receipt_score(b);
  if (score_a != score_b) return score_a > score_b;
  if (a->on_time != b->on_time) return a->on_time > b->on_time;
  if (a->recoveries != b->recoveries) return a->recoveries < b->recoveries;
  return a->code < b->code;
}

/* Displace an older entry for the same code, then insert the improved grade. */
int ledger_add(struct Ledger *ledger, struct Receipt *receipt) {
  for (int i = 0; i < ledger->count; ++i) {
    if (ledger->best[i].code != receipt->code) continue;
    if (!outranks(receipt, ledger->best + i)) return 0;
    --ledger->count;
    for (int j = i; j < ledger->count; ++j) ledger->best[j] = ledger->best[j + 1];
    break;
  }
  int index = 0;
  while (index < ledger->count && !outranks(receipt, ledger->best + index)) ++index;
  if (index == LEDGER_SLOTS) return 0;
  if (ledger->count < LEDGER_SLOTS) ++ledger->count;
  for (int i = ledger->count - 1; i > index; --i) ledger->best[i] = ledger->best[i - 1];
  ledger->best[index] = *receipt;
  return 1;
}

/* Compact corruption check over the marker and the declared payload bytes. */
static unsigned checksum(const unsigned char *bytes) {
  unsigned sum = 0x64B9u;
  for (int i = 0; i < RECEIPT_PAYLOAD; ++i) sum = (sum ^ bytes[i]) * 257u;
  return sum & 0xFFFFu;
}

/* Keep the byte layout explicit so file records survive native ABI changes. */
void receipt_write(unsigned char *bytes, const struct Receipt *receipt) {
  bytes[0] = 'N';
  bytes[1] = '1';
  bytes[2] = receipt->code & BYTE_MASK;
  bytes[3] = receipt->code >> 8;
  bytes[4] = receipt->on_time;
  bytes[5] = receipt->recoveries;
  unsigned sum = checksum(bytes);
  bytes[6] = sum & BYTE_MASK;
  bytes[7] = sum >> 8;
}

/* Validate before publishing so a damaged receipt cannot replace good scores. */
int receipt_read(struct Receipt *receipt, const unsigned char *bytes) {
  int code = (int)bytes[2] + ((int)bytes[3] << 8);
  unsigned sum = bytes[6] | ((unsigned)bytes[7] << 8);
  if (bytes[0] != 'N' || bytes[1] != '1' || code >= RUN_CODE_COUNT ||
      bytes[4] > total_mail() || checksum(bytes) != sum) return 0;
  /* Unpack the count pair with word-width operations for bcc's member stores. */
  unsigned counts = bytes[4] | ((unsigned)bytes[5] << 8);
  receipt->code = code;
  receipt->on_time = (int)(counts & BYTE_MASK);
  receipt->recoveries = (int)(counts >> 8);
  return 1;
}
