#include "gradido_blockchain_core/data/wire/gradido_transaction.h"

#include "../../mapping/pb_size.h"
#include "../../mapping/pb_workspace.h"

#include "arnm/arena.h"
#include "gradido_blockchain_core/data/proto/gradido/basic_types.h"
#include "gradido_blockchain_core/data/proto/gradido/gradido_transaction.h"
#include "gradido_blockchain_core/mapping/pbtools_from_wire.h"
#include "gradido_blockchain_core/mapping/wire_from_pbtools.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_blockchain_core/types/ledger_anchor.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

void grdw_gradido_transaction_init(grdw_gradido_transaction *tx) {
  if (!tx) { return; }
  memset(tx, 0, sizeof(grdw_gradido_transaction));
}

arnm_result grdw_gradido_transaction_reserve_sig_map(
    grdw_gradido_transaction *tx, uint8_t sig_map_count, arnm *allocator
) {
  if (!allocator || !tx) { return ARNM_ERROR_NULL_POINTER; }
  if (!sig_map_count) { return ARNM_ERROR_INVALID_PARAM; }
  arnm_result result = arnm_alloc(
      (uint8_t **)&tx->sig_map, sizeof(grdw_signature_pair_view) * sig_map_count, allocator
  );
  if (ARNM_SUCCESS != result) { return result; }

  tx->sig_map_count = sig_map_count;
  return ARNM_SUCCESS;
}

arnm_result grdw_gradido_transaction_set_sig_pair(
    grdw_gradido_transaction *tx, const grdw_signature_pair_view *sig_pair, uint8_t index
) {
  if (!tx || !sig_pair || !sig_pair->public_key || !sig_pair->signature) {
    return ARNM_ERROR_NULL_POINTER;
  }
  if (index >= tx->sig_map_count) { return ARNM_ERROR_ARRAY_INDEX_OUT_OF_BOUNDS; }
  tx->sig_map[index] = *sig_pair;
  return ARNM_SUCCESS;
}

/*
*
#define PBTOOLS_BAD_WIRE_TYPE                                   1
#define PBTOOLS_OUT_OF_DATA                                     2
#define PBTOOLS_OUT_OF_MEMORY                                   3
#define PBTOOLS_ENCODE_BUFFER_FULL                              4
#define PBTOOLS_BAD_FIELD_NUMBER                                5
#define PBTOOLS_VARINT_OVERFLOW                                 6
#define PBTOOLS_SEEK_OVERFLOW                                   7
#define PBTOOLS_LENGTH_DELIMITED_OVERFLOW                       8
*/

arnm_result grdw_gradido_transaction_decode(
    grdw_gradido_transaction *tx, const arnm_memory_block *binary_src, arnm *allocator
) {
  if (!tx || !binary_src || !binary_src->data || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  if (!binary_src->size) { return ARNM_ERROR_INVALID_PARAM; }

  // The workspace stays put on every failing exit below — see pb_workspace.h, it is deliberate.
  arnm_memory_block workspace;
  arnm_result result = grdm_pb_workspace_take(
      &workspace, (uint64_t)binary_src->size + GRDM_PB_DECODE_SLACK, allocator
  );
  if (ARNM_SUCCESS != result) { return result; }

  struct proto_gradido_gradido_transaction_t *proto_tx = NULL;
  do {
    proto_tx = proto_gradido_gradido_transaction_new(workspace.data, workspace.size);
    if (!proto_tx) { return ARNM_ERROR_OUT_OF_MEMORY; }
    int decoded =
        proto_gradido_gradido_transaction_decode(proto_tx, binary_src->data, binary_src->size);
    result = grdm_pb_decode_finish(
        &workspace, proto_tx->base.heap_p->pos, decoded, binary_src->size, allocator
    );
  } while (ARNM_ERROR_OUT_OF_MEMORY == result && grdm_pb_workspace_grow(&workspace, allocator));
  if (ARNM_SUCCESS != result) { return result; }

  // The workspace is not given back: the wire copy is allocated on top of it, so an arena could
  // not reclaim it anyway. It goes with the caller's reset.
  return grdm_gradido_transaction_from_pb(tx, proto_tx, allocator);
}

arnm_result grdw_gradido_transaction_encode(
    arnm_memory_block *binary_dst,
    int *final_size,
    const grdw_gradido_transaction *tx,
    arnm *allocator
) {
  if (!binary_dst || !tx || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  if (!binary_dst->size) { return ARNM_ERROR_INVALID_PARAM; }

  // An encode takes all that is left: pbtools only builds structs here, the bytes fields point
  // into the wire struct, and the workspace goes back before this returns. Sizing it first was
  // measured, and cost more than it saved.
  arnm_memory_block workspace;
  arnm_result result = grdm_pb_workspace_take(&workspace, UINT64_MAX, allocator);
  if (ARNM_SUCCESS != result) { return result; }

  struct proto_gradido_gradido_transaction_t *proto_tx =
      proto_gradido_gradido_transaction_new(workspace.data, workspace.size);
  result = proto_tx ? grdm_gradido_transaction_from_wire(proto_tx, tx) : ARNM_ERROR_OUT_OF_MEMORY;

  int resultSize =
      ARNM_SUCCESS == result
          ? proto_gradido_gradido_transaction_encode(proto_tx, binary_dst->data, binary_dst->size)
          : 0;
  // the workspace is the arena's tail here, so this returns its bytes on every path
  arnm_memory_block_free(&workspace, allocator);
  if (ARNM_SUCCESS != result) { return result; }

  if (PBTOOLS_ENCODE_BUFFER_FULL == -resultSize) { return ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL; }
  if (PBTOOLS_OUT_OF_MEMORY == -resultSize) { return ARNM_ERROR_OUT_OF_MEMORY; }
  if (resultSize < 0) { return ARNM_ERROR_ENCODE_FAILED; }
  if (final_size) { *final_size = resultSize; }
  return ARNM_SUCCESS;
}

/** Inner size of a gradido transaction, shared with the confirmed transaction that wraps it. */
static uint64_t gradido_transaction_size(const grdw_gradido_transaction *tx) {
  uint64_t total = grdm_pb_size_bytes_field(tx->body_bytes.size);
  if (tx->sig_map_count) {
    const uint64_t pair = grdm_pb_size_message_field(
        grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE) +
        grdm_pb_size_bytes_field(SIGN_SIGNATURE_SIZE)
    );
    total += grdm_pb_size_message_field(pair * tx->sig_map_count);
  }
  if (GRDT_LEDGER_ANCHOR_UNSPECIFIED != tx->pairing_ledger_anchor.type) {
    total += grdm_pb_size_message_field(grdm_pb_size_ledger_anchor(&tx->pairing_ledger_anchor));
  }
  return total;
}

arnm_result grdw_gradido_transaction_encoded_size(
    const grdw_gradido_transaction *tx, uint32_t *size
) {
  if (!tx || !size) { return ARNM_ERROR_NULL_POINTER; }
  const uint64_t total = gradido_transaction_size(tx);
  if (total > UINT32_MAX) { return ARNM_ERROR_ARITHMETIC_OVERFLOW; }
  *size = (uint32_t)total;
  return ARNM_SUCCESS;
}

void grdw_gradido_transaction_free(grdw_gradido_transaction *tx, arnm *allocator) {
  if (!tx || !allocator) { return; }
  // body_bytes is a view and goes with whoever owns its bytes
  arnm_free(
      (uint8_t *)tx->sig_map, sizeof(grdw_signature_pair_view) * tx->sig_map_count, allocator
  );
  grdw_gradido_transaction_init(tx);
}
