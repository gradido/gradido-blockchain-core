#include "gradido_blockchain_core/data/wire/transaction_body.h"

#include "../../mapping/pb_size.h"
#include "../../mapping/pb_workspace.h"

#include "arnm/arena.h"
#include "gradido_blockchain_core/data/proto/gradido/basic_types.h"
#include "gradido_blockchain_core/data/proto/gradido/transaction_body.h"
#include "gradido_blockchain_core/mapping/pbtools_from_wire.h"
#include "gradido_blockchain_core/mapping/wire_from_pbtools.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_blockchain_core/types/transaction.h"
#include "gradido_blockchain_core/utils/version.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

void grdw_transaction_body_init(grdw_transaction_body *body) {
  if (!body) { return; }
  memset(body, 0, sizeof(grdw_transaction_body));
}

arnm_result grdw_transaction_body_reserve_memos(
    grdw_transaction_body *body, size_t memos_count, arnm *allocator
) {
  if (!body) { return ARNM_ERROR_NULL_POINTER; }
  if (memos_count > 255) { return ARNM_ERROR_INVALID_PARAM; }
  arnm_result result = arnm_alloc(
      (uint8_t **)&body->memos, (uint32_t)(sizeof(grdw_encrypted_memo) * memos_count), allocator
  );
  if (ARNM_SUCCESS != result) { return result; }

  body->memos_count = (uint8_t)memos_count;
  return ARNM_SUCCESS;
}

arnm_result grdw_transaction_body_set_memo(
    grdw_transaction_body *body, const grdw_encrypted_memo *memo, uint8_t index
) {
  if (!body || !body->memos || !memo || !memo->memo.data) { return ARNM_ERROR_NULL_POINTER; }
  if (!memo->memo.size) { return ARNM_ERROR_INVALID_PARAM; }
  if (index >= body->memos_count) { return ARNM_ERROR_ARRAY_INDEX_OUT_OF_BOUNDS; }
  body->memos[index] = *memo;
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
arnm_result grdw_transaction_body_decode(
    grdw_transaction_body *body, const arnm_memory_block *binarySrc, arnm *allocator
) {
  if (!body || !binarySrc || !binarySrc->data || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  if (!binarySrc->size) { return ARNM_ERROR_INVALID_PARAM; }

  // The workspace stays put on every failing exit below — see pb_workspace.h, it is deliberate.
  arnm_memory_block workspace;
  arnm_result result = grdm_pb_workspace_take(
      &workspace, (uint64_t)binarySrc->size + GRDM_PB_DECODE_SLACK, allocator
  );
  if (ARNM_SUCCESS != result) { return result; }

  struct proto_gradido_transaction_body_t *proto_body = NULL;
  do {
    proto_body = proto_gradido_transaction_body_new(workspace.data, workspace.size);
    if (!proto_body) { return ARNM_ERROR_OUT_OF_MEMORY; }
    int decoded =
        proto_gradido_transaction_body_decode(proto_body, binarySrc->data, binarySrc->size);
    result = grdm_pb_decode_finish(
        &workspace, proto_body->base.heap_p->pos, decoded, binarySrc->size, allocator
    );
  } while (ARNM_ERROR_OUT_OF_MEMORY == result && grdm_pb_workspace_grow(&workspace, allocator));
  if (ARNM_SUCCESS != result) { return result; }

  // The workspace is not given back: the wire copy is allocated on top of it, so an arena could
  // not reclaim it anyway. It goes with the caller's reset.
  return grdm_transaction_body_from_pbtools(body, proto_body, allocator);
}

arnm_result grdw_transaction_body_encode(
    arnm_memory_block *binaryDst,
    int *final_size,
    const grdw_transaction_body *body,
    arnm *allocator
) {
  if (!binaryDst || !body || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  if (!binaryDst->size) { return ARNM_ERROR_INVALID_PARAM; }

  // An encode takes all that is left: pbtools only builds structs here, the bytes fields point
  // into the wire struct, and the workspace goes back before this returns. Sizing it first was
  // measured, and cost more than it saved.
  arnm_memory_block workspace;
  arnm_result result = grdm_pb_workspace_take(&workspace, UINT64_MAX, allocator);
  if (ARNM_SUCCESS != result) { return result; }

  struct proto_gradido_transaction_body_t *proto_body =
      proto_gradido_transaction_body_new(workspace.data, workspace.size);
  result =
      proto_body ? grdm_transaction_body_from_wire(proto_body, body) : ARNM_ERROR_OUT_OF_MEMORY;

  int resultSize =
      ARNM_SUCCESS == result
          ? proto_gradido_transaction_body_encode(proto_body, binaryDst->data, binaryDst->size)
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

static uint64_t transfer_size(const grdw_gradido_transfer *transfer) {
  return grdm_pb_size_message_field(grdm_pb_size_transfer_amount(&transfer->sender)) +
         grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE);
}

/** Inner size of the one transaction the body carries; false for a type the encoder refuses. */
static bool data_size(const grdw_transaction_body *body, uint64_t *size) {
  switch (body->transaction_type) {
  case GRDT_TRANSACTION_NONE:
    *size = 0;
    return true;
  case GRDT_TRANSACTION_TRANSFER:
    *size = grdm_pb_size_message_field(transfer_size(&body->transfer));
    return true;
  case GRDT_TRANSACTION_CREATION:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_message_field(grdm_pb_size_transfer_amount(&body->creation.recipient)) +
        grdm_pb_size_message_field(
            grdm_pb_size_varint_field((uint64_t)body->creation.target_date.seconds)
        )
    );
    return true;
  case GRDT_TRANSACTION_COMMUNITY_FRIENDS_UPDATE:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_varint_field(body->community_friends_update.color_fusion ? 1u : 0u)
    );
    return true;
  case GRDT_TRANSACTION_REGISTER_ADDRESS:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE) +
        grdm_pb_size_varint_field((uint64_t)(int64_t)body->register_address.address_type) +
        grdm_pb_size_bytes_field(GENERIC_HASH_SIZE) +
        grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE) +
        grdm_pb_size_varint_field(body->register_address.derivation_index)
    );
    return true;
  case GRDT_TRANSACTION_DEFERRED_TRANSFER:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_message_field(transfer_size(&body->deferred_transfer.transfer)) +
        grdm_pb_size_message_field(
            grdm_pb_size_varint_field(body->deferred_transfer.timeout_duration)
        )
    );
    return true;
  case GRDT_TRANSACTION_COMMUNITY_ROOT:
    *size = grdm_pb_size_message_field(3u * grdm_pb_size_bytes_field(SIGN_PUBLIC_KEY_SIZE));
    return true;
  case GRDT_TRANSACTION_REDEEM_DEFERRED_TRANSFER:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_varint_field(body->redeem_deferred_transfer.deferred_transfer_transaction_nr) +
        grdm_pb_size_message_field(transfer_size(&body->redeem_deferred_transfer.transfer))
    );
    return true;
  case GRDT_TRANSACTION_TIMEOUT_DEFERRED_TRANSFER:
    *size = grdm_pb_size_message_field(
        grdm_pb_size_varint_field(body->timeout_deferred_transfer.deferred_transfer_transaction_nr)
    );
    return true;
  default:
    return false;
  }
}

arnm_result grdw_transaction_body_encoded_size(const grdw_transaction_body *body, uint32_t *size) {
  if (!body || !size) { return ARNM_ERROR_NULL_POINTER; }
  uint64_t total = 0;
  if (!data_size(body, &total)) { return ARNM_ERROR_ENUM_UNKNOWN; }
  for (uint8_t i = 0; i < body->memos_count; ++i) {
    total += grdm_pb_size_message_field(
        grdm_pb_size_varint_field((uint64_t)(int64_t)body->memos[i].type) +
        grdm_pb_size_bytes_field(body->memos[i].memo.size)
    );
  }
  total += grdm_pb_size_message_field(grdm_pb_size_timestamp(&body->created_at));
  total += grdm_pb_size_varint_field(GRDU_GRADIDO_PROTOCOL_VERSION);
  total += grdm_pb_size_varint_field((uint64_t)(int64_t)body->type);
  total += grdm_pb_size_bytes_field(body->other_community_uuid ? ARNM_UUID_BINARY_SIZE : 0u);
  if (total > UINT32_MAX) { return ARNM_ERROR_ARITHMETIC_OVERFLOW; }
  *size = (uint32_t)total;
  return ARNM_SUCCESS;
}

void grdw_transaction_body_free(grdw_transaction_body *body, arnm *allocator) {
  if (!body || !allocator) { return; }
  // the memo bytes and other_community_uuid are views and go with whoever owns their bytes
  if (body->memos_count) {
    arnm_free((uint8_t *)body->memos, sizeof(grdw_encrypted_memo) * body->memos_count, allocator);
  }
  grdw_transaction_body_init(body);
}
