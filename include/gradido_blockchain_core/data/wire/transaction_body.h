#ifndef GRADIDO_BLOCKCHAIN_C_DATA_WIRE_TRANSACTION_BODY_H
#define GRADIDO_BLOCKCHAIN_C_DATA_WIRE_TRANSACTION_BODY_H

#include "basic_types.h"

#include "arnm/memory_block.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_blockchain_core/types/cross_group.h"
#include "gradido_blockchain_core/types/transaction.h"
#include "specific_transactions.h"

/** @defgroup wire Wire Format Serialization
 *  @ingroup data
 *  @brief Binary encoding and decoding for blockchain data structures
 */

/** @defgroup grdw_transaction_body grdw_transaction_body
 *  @ingroup wire
 *  @brief Transaction body with memos and cross-group support
 *  @{
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Transaction body carrying memos, cross-group metadata, and transaction payload.
 *
 * The body holds encrypted memos for privacy, an optional target community UUID for
 * cross-group transactions, a creation timestamp, and a union of all possible
 * transaction types. It flows through the network as the core container of economic intent.
 *
 * **Ownership.** The body owns its `memos` array and nothing it points at: each memo's bytes
 * and `other_community_uuid` are views. After a decode they point into the pbtools workspace of
 * the decoding arena; for an encode the caller keeps them alive until the encode returns.
 */
typedef struct grdw_transaction_body {
  //! Array of encrypted memos, allocated via reserve_memos and owned by the body.
  grdw_encrypted_memo *memos;
  //! Optional 16-byte UUID of the target community for cross-group transactions. A view.
  uint8_t *other_community_uuid;
  //! Timestamp marking when the transaction was created.
  grdd_timestamp created_at;
  union {
    //! Simple transfer of Gradido between two accounts, if transaction_type =
    //! GRDT_TRANSACTION_TRANSFER
    grdw_gradido_transfer transfer;
    //! Creation of new Gradido through active basic income, if transaction_type =
    //! GRDT_TRANSACTION_CREATION
    grdw_gradido_creation creation;
    grdw_community_friends_update community_friends_update;
    //! Register a human-readable address linked to a public key, if transaction_type =
    //! GRDT_TRANSACTION_REGISTER_ADDRESS
    grdw_register_address register_address;
    //! Transfer GDD to seeded address, used for transaction links, if transaction_type =
    //! GRDT_TRANSACTION_DEFERRED_TRANSFER
    grdw_gradido_deferred_transfer deferred_transfer;
    //! Define a new community root identity, only first tx per community, if transaction_type =
    //! GRDT_TRANSACTION_COMMUNITY_ROOT
    grdw_community_root community_root;
    //! Redeem a deferred transfer, change back to sender, if transaction_type =
    //! GRDT_TRANSACTION_REDEEM_DEFERRED_TRANSFER
    grdw_gradido_redeem_deferred_transfer redeem_deferred_transfer;
    //! Timeout of a deferred transfer, returning funds to sender, if transaction_type =
    //! GRDT_TRANSACTION_TIMEOUT_DEFERRED_TRANSFER
    grdw_gradido_timeout_deferred_transfer timeout_deferred_transfer;
  };
  //! Discriminant indicating which union member is active and which transaction type this is
  grdt_transaction transaction_type;
  //! Cross-group type (local, incoming, outgoing or cross).
  grdt_cross_group type;
  //! Number of memos
  uint8_t memos_count;
} grdw_transaction_body;

/**
 * @brief Initialize a transaction body to a clean, empty state.
 *
 * Sets all pointers to null and numeric fields to zero. The body emerges
 * ready to receive its first allocation and payload.
 *
 * @param[out] body  Transaction body to initialize.
 */
void grdw_transaction_body_init(grdw_transaction_body *body);

/**
 * @brief Reserve memory for a given number of memo slots.
 *
 * Allocates an array of memos using the provided allocator. This must
 * be called before any set_memo operation. The array breathes
 * into existence, holding space for encrypted messages.
 *
 * @param[in/out] body          Transaction body to reserve memos in. Must not be NULL.
 * @param[in]     memos_count   Number of memo slots to allocate. Max 255.
 * @param[in]     allocator     Memory allocator for the pointer array, or NULL for malloc.
 * @retval ARNM_SUCCESS              Slots reserved, @p body owns the array.
 * @retval ARNM_ERROR_NULL_POINTER   @p body is NULL.
 * @retval ARNM_ERROR_INVALID_PARAM  @p memos_count is above 255.
 * @retval ARNM_ERROR_OUT_OF_MEMORY  the allocator has no room for the array.
 */
arnm_result grdw_transaction_body_reserve_memos(
    grdw_transaction_body *body, size_t memos_count, arnm *allocator
);

/**
 * @brief Point a reserved memo slot at an encrypted memo.
 *
 * Stores the type and the memory block of @p memo, not a copy of its bytes: the caller keeps
 * them alive as long as the body is used. The caller must have called reserve_memos first.
 *
 * @param[in,out] body  Transaction body to receive the memo.
 * @param[in]     memo  Memo to store; its block must not be empty.
 * @param[in]     index Target slot index.
 * @retval ARNM_SUCCESS                         Memo stored.
 * @retval ARNM_ERROR_NULL_POINTER              @p body, its memo array, @p memo or its data is
 *                                              NULL.
 * @retval ARNM_ERROR_INVALID_PARAM             The memo block is empty.
 * @retval ARNM_ERROR_ARRAY_INDEX_OUT_OF_BOUNDS @p index is not below `memos_count`.
 */
arnm_result grdw_transaction_body_set_memo(
    grdw_transaction_body *body, const grdw_encrypted_memo *memo, uint8_t index
);

/**
 * @brief Decode a transaction body from binary wire format.
 *
 * Parses the binary representation and populates the body structure, including
 * the transaction payload union and all memos. Requires an area allocator for
 * nested allocations. The binary stream settles into structured form.
 *
 * The memos and `other_community_uuid` of @p body point into the pbtools workspace this decode
 * leaves in @p allocator, not into @p binary_src: the source may go away right after the call,
 * the arena's contents may not while @p body is in use.
 *
 * @param[out] body       Transaction body to populate.
 * @param[in]  binary_src  Source memory block containing binary data.
 * @param[in]  allocator  Area allocator for nested allocations.
 * @return                ARNM_SUCCESS on success,
 *                        ARNM_ERROR_OUT_OF_MEMORY if allocater hasn't enough space.
 * @note                  The allocator must be an area allocator; memory is
 *                        not freed individually but as a whole.
 * @whisper                From chaos comes form
 */
arnm_result grdw_transaction_body_decode(
    grdw_transaction_body *body, const arnm_memory_block *binary_src, arnm *allocator
);

/**
 * @brief Encode a transaction body into binary wire format.
 *
 * Serializes the body structure, including the active transaction payload and
 * all memos, into a compact binary representation. The encoded form travels
 * across the network, carrying economic intent between nodes.
 *
 * @param[out] binary_dst   Destination memory block for encoded data.
 * @param[out] final_size  Number of bytes written to binary_dst.
 * @param[in]  body        Transaction body to encode.
 * @param[in]  allocator  Memory allocator for temporary encoding buffers.
 * @return                ARNM_SUCCESS on success
 *                        ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL if binary_dst is to small
 *                        ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough capacity
 *                        ARNM_ERROR_ENCODE_FAILED should only happen on message schema update
 * @whisper                Form becomes message
 */
arnm_result grdw_transaction_body_encode(
    arnm_memory_block *binary_dst,
    int *final_size,
    const grdw_transaction_body *body,
    arnm *allocator
);

/**
 * @brief Exact number of bytes grdw_transaction_body_encode() writes for @p body.
 *
 * Counted from the struct alone, without pbtools and without a workspace. The destination
 * handed to the encode needs **one byte more**: pbtools writes from the end of the buffer towards
 * the front and refuses to fill it to the last byte, so a buffer of exactly this size comes back
 * ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL. The output is then moved one byte to the front.
 *
 * For size, not for speed: counting first and encoding into the smallest buffer was measured
 * 3 to 12 percent slower than encoding into a large one, the count costs more than the shorter
 * move saves. Use it where the size is needed before the bytes, to allocate or to reserve room.
 *
 * @param[in]  body  The transaction body to measure; not NULL.
 * @param[out] size Receives the byte count; untouched on failure.
 * @retval ARNM_SUCCESS                      Counted.
 * @retval ARNM_ERROR_NULL_POINTER           An argument is NULL.
 * @retval ARNM_ERROR_ARITHMETIC_OVERFLOW    The message would be larger than `UINT32_MAX`.
 * @retval ARNM_ERROR_ENUM_UNKNOWN          `transaction_type` names no transaction type.
 * @whisper The shape of the message, known before it is written
 */
arnm_result grdw_transaction_body_encoded_size(const grdw_transaction_body *body, uint32_t *size);

/**
 * @brief Free all memory owned by a transaction body.
 *
 * Releases the memo array, the one allocation the body owns; the bytes its views point at
 * stay where they are. The body dissolves back to a clean state, ready for reuse or
 * destruction.
 *
 * @param[in/out] body      Transaction body to free.
 * @param[in]     allocator Memory allocator used for allocating memory.
 */
void grdw_transaction_body_free(grdw_transaction_body *body, arnm *allocator);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* GRADIDO_BLOCKCHAIN_C_DATA_WIRE_TRANSACTION_BODY_H */
