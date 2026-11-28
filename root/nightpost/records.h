#ifndef NIGHTPOST_RECORDS_H
#define NIGHTPOST_RECORDS_H

#define LEDGER_SLOTS 5
#define RECEIPT_BYTES 8
#define RECOVERY_LIMIT 255

/* A completed Night Run names its code, punctual waybills, and recoveries. */
struct Receipt {
  int code;
  int on_time;
  int recoveries;
};

/* Retain only the best completed receipt for each of the top five codes. */
struct Ledger {
  int count;
  struct Receipt best[LEDGER_SLOTS];
};

/* Return the score printed on a completed Night Run receipt. */
int receipt_score(const struct Receipt *receipt);

/* Insert an improved receipt in rank order. Return one if it qualifies. */
int ledger_add(struct Ledger *ledger, struct Receipt *receipt);

/* Encode a fixed-width, checksummed receipt for the incremental SD1 journal. */
void receipt_write(unsigned char *bytes, const struct Receipt *receipt);

/* Decode only a whole receipt with a valid code, grade, and checksum. */
int receipt_read(struct Receipt *receipt, const unsigned char *bytes);

#endif
