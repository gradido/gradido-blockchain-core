#ifndef GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_SIZE_H
#define GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_SIZE_H

#include "arnm/converter.h"
#include "gradido_blockchain_core/const.h"
#include "gradido_blockchain_core/data/timestamp.h"
#include "gradido_blockchain_core/data/wire/basic_types.h"
#include "gradido_blockchain_core/data/wire/hiero.h"
#include "gradido_blockchain_core/data/wire/ledger_anchor.h"
#include "gradido_blockchain_core/types/ledger_anchor.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * @file
 * @brief Exact protobuf sizes of wire structs, counted the way pbtools writes them.
 *
 * Internal mapping helper, used by the `*_encoded_size` functions in `src/data/wire`; not part
 * of the public API.
 *
 * Every count here mirrors two things at once: which fields `src/mapping/pbtools_from_wire.c`
 * fills in, and what the generated encoders do with them. pbtools leaves out a scalar that is
 * 0 and a bytes field that is empty, writes a sub-message whenever it exists, even empty, and
 * writes the members of a `oneof` even when they are 0 (the `_always` calls). A negative
 * `int32` or `int64` is sign extended and takes ten bytes. All fields of these messages have
 * numbers below 16, so every tag is one byte.
 *
 * Sizes add up in 64 bits: 255 memos of up to 4 GiB each would wrap 32. The public functions
 * check the total against `UINT32_MAX` once, at the end.
 *
 * When the mapping or the `.proto` changes, these change with it; the tests compare them with
 * the real encoder for every fixture and every transaction type.
 *
 * @whisper Counting the steps before walking them
 */

/** Bytes of a varint of @p value: seven bits per byte, at least one. */
static inline uint64_t grdm_pb_size_varint(uint64_t value) {
  // a loop and not __builtin_clzll: fewer instructions, but measured slower on baseline x86_64
  uint64_t bytes = 1;
  while (value >= 0x80u) {
    value >>= 7;
    ++bytes;
  }
  return bytes;
}

/** A varint field that is left out when 0; @p value as pbtools sees it, sign extended. */
static inline uint64_t grdm_pb_size_varint_field(uint64_t value) {
  return value ? 1u + grdm_pb_size_varint(value) : 0u;
}

/**
 * An enum field, left out when 0. pbtools hands an enum to its writer as `int`, so the caller
 * converts through `int32_t` as the mapping does: a value above `INT32_MAX`, which a C enum with
 * only non-negative members can hold as `unsigned int`, arrives negative and takes ten bytes.
 */
static inline uint64_t grdm_pb_size_enum_field(int32_t value) {
  return grdm_pb_size_varint_field((uint64_t)(int64_t)value);
}

/** A varint field that is written even when 0, as a member of a `oneof`. */
static inline uint64_t grdm_pb_size_varint_field_always(uint64_t value) {
  return 1u + grdm_pb_size_varint(value);
}

/** A bytes field, left out when empty. */
static inline uint64_t grdm_pb_size_bytes_field(uint64_t length) {
  return length ? 1u + grdm_pb_size_varint(length) + length : 0u;
}

/** A sub-message that exists: tag, length and the @p inner bytes, even when there are none. */
static inline uint64_t grdm_pb_size_message_field(uint64_t inner) {
  return 1u + grdm_pb_size_varint(inner) + inner;
}

static inline uint64_t grdm_pb_size_timestamp(const grdd_timestamp *timestamp) {
  return grdm_pb_size_varint_field((uint64_t)timestamp->seconds) +
         grdm_pb_size_varint_field((uint64_t)(int64_t)timestamp->nanos);
}

static inline uint64_t grdm_pb_size_transfer_amount(const grdw_transfer_amount *amount) {
  return grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE) +
         grdm_pb_size_varint_field((uint64_t)amount->amount) +
         grdm_pb_size_bytes_field(ARNM_UUID_BINARY_SIZE);
}

static inline uint64_t grdm_pb_size_ledger_anchor(const grdw_ledger_anchor *anchor) {
  uint64_t size = grdm_pb_size_enum_field((int32_t)anchor->type);
  if (GRDT_LEDGER_ANCHOR_HIERO_TRANSACTION_ID != anchor->type) {
    return size + grdm_pb_size_varint_field_always(anchor->id);
  }
  const grdw_hiero_transaction_id *id = &anchor->hiero_transaction_id;
  // the account number is a oneof member; nonce and scheduled are always 0 and left out
  const uint64_t account_id = grdm_pb_size_varint_field((uint64_t)id->accountID.shardNum) +
                              grdm_pb_size_varint_field((uint64_t)id->accountID.realmNum) +
                              grdm_pb_size_varint_field_always((uint64_t)id->accountID.accountNum);
  const uint64_t transaction_id =
      grdm_pb_size_message_field(grdm_pb_size_timestamp(&id->transactionValidStart)) +
      grdm_pb_size_message_field(account_id);
  return size + grdm_pb_size_message_field(transaction_id);
}

#endif // GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_SIZE_H
