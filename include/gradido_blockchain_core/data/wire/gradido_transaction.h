#ifndef GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_GRADIDO_TRANSACTION_H
#define GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_GRADIDO_TRANSACTION_H

#include "arnm/memory_block.h"
#include "basic_types.h"
#include "gradido_blockchain_core/result.h"
#include "ledger_anchor.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup grdw_gradido_transaction grdw_gradido_transaction
 *  @ingroup wire
 *  @brief Gradido transaction with signatures and body bytes
 *  @{
 */

/**
 * @brief Gradido transaction with signature map and serialized body.
 *
 * Contains an array of signature pairs, the serialized transaction body bytes,
 * a pairing ledger anchor for cross-group transactions, and the signature count.
 * The transaction carries authorization through signatures and the signed body as raw bytes.
 *
 * **Ownership.** The transaction owns its `sig_map` array and nothing it points at: the
 * signatures and `body_bytes` are views. After a decode they point into the pbtools workspace
 * of the decoding arena and live exactly as long as that arena's contents; for an encode the
 * caller points them at bytes it keeps alive until the encode returns.
 */
typedef struct grdw_gradido_transaction {
  //! Array of signature views, allocated via reserve_sig_map and owned by the transaction.
  grdw_signature_pair_view *sig_map;
  //! Protobuf serialized transaction body, payload of the signatures. A view, never owned.
  arnm_memory_block body_bytes;
  //! Ledger anchor for pairing transaction by cross-group transactions
  grdw_ledger_anchor pairing_ledger_anchor;
  //! Number of signature pairs in the array.
  uint8_t sig_map_count;
} grdw_gradido_transaction;

/**
 * @brief Initialize a gradido transaction to a clean, empty state.
 *
 * Sets all pointers to null and numeric fields to zero. The transaction emerges
 * ready to receive its signatures and body bytes.
 *
 * @param[out] tx  Gradido transaction to initialize.
 */
void grdw_gradido_transaction_init(grdw_gradido_transaction *tx);

/**
 * @brief Reserve memory for a given number of signature pairs.
 *
 * Allocates an array of signature views using the provided allocator.
 * This must be called before any set_sig_pair operations. The array breathes
 * into existence, holding space for authorizations.
 *
 * @param[in/out] tx            Gradido transaction to reserve signatures in.
 * @param[in]     sig_map_count Number of signature slots to allocate. Max 255.
 * @param[in]     allocator     Memory allocator for the pointer array.
 * @return                      ARNM_SUCCESS on success, ARNM_ERROR_OUT_OF_MEMORY if allocator
 *                              hasn't enough space.
 */
arnm_result grdw_gradido_transaction_reserve_sig_map(
    grdw_gradido_transaction *tx, uint8_t sig_map_count, arnm *allocator
);

/**
 * @brief Point a reserved slot at a public key and its signature.
 *
 * Stores the two pointers of @p sig_pair, not the bytes behind them: 32 bytes of public key
 * and 64 bytes of signature that the caller keeps alive as long as the transaction is used.
 * The caller must have called reserve_sig_map first.
 *
 * @param[in,out] tx       Gradido transaction to receive the view.
 * @param[in]     sig_pair The view to store; both of its pointers must be set.
 * @param[in]     index    Target slot index.
 * @retval ARNM_SUCCESS                         View stored.
 * @retval ARNM_ERROR_NULL_POINTER              @p tx, @p sig_pair or one of its pointers is NULL.
 * @retval ARNM_ERROR_ARRAY_INDEX_OUT_OF_BOUNDS @p index is not below `sig_map_count`.
 */
arnm_result grdw_gradido_transaction_set_sig_pair(
    grdw_gradido_transaction *tx, const grdw_signature_pair_view *sig_pair, uint8_t index
);

/**
 * @brief Decode a gradido transaction from protobuf binary wire format.
 *
 * Parses the binary representation and populates the transaction structure.
 * Requires an area allocator for nested allocations. The binary stream settles into
 * transaction form.
 *
 * The signatures and `body_bytes` of @p tx point into the pbtools workspace this decode leaves
 * in @p allocator, not into @p binary_src: the source may go away right after the call, the
 * arena's contents may not while @p tx is in use.
 *
 * @param[out] tx       Gradido transaction to populate.
 * @param[in]  binary_src Source memory block containing binary data.
 * @param[in]  allocator Area allocator for nested allocations.
 * @return              ARNM_SUCCESS on success,
 *                      ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough space.
 * @note                The allocator must be an area allocator; memory is
 *                      not freed individually but as a whole.
 */
arnm_result grdw_gradido_transaction_decode(
    grdw_gradido_transaction *tx, const arnm_memory_block *binary_src, arnm *allocator
);

/**
 * @brief Encode a gradido transaction into protobuf binary wire format.
 *
 * Serializes the transaction structure into a compact binary representation.
 * The encoded form travels across the network, carrying signed intent between nodes.
 *
 * @param[out] binary_dst   Destination memory block for encoded data.
 * @param[out] final_size  Number of bytes written to binary_dst.
 * @param[in]  tx          Gradido transaction to encode.
 * @param[in]  allocator   Memory allocator for temporary encoding buffers.
 * @return                ARNM_SUCCESS on success
 *                        ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL if binary_dst is to small
 *                        ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough capacity
 *                        ARNM_ERROR_ENCODE_FAILED should only happen on message schema update
 * @whisper                Authorization becomes message
 */
arnm_result grdw_gradido_transaction_encode(
    arnm_memory_block *binary_dst,
    int *final_size,
    const grdw_gradido_transaction *tx,
    arnm *allocator
);

/**
 * @brief Exact number of bytes grdw_gradido_transaction_encode() writes for @p tx.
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
 * @param[in]  tx  The gradido transaction to measure; not NULL.
 * @param[out] size Receives the byte count; untouched on failure.
 * @retval ARNM_SUCCESS                      Counted.
 * @retval ARNM_ERROR_NULL_POINTER           An argument is NULL.
 * @retval ARNM_ERROR_ARITHMETIC_OVERFLOW    The message would be larger than `UINT32_MAX`.
 */
arnm_result grdw_gradido_transaction_encoded_size(
    const grdw_gradido_transaction *tx, uint32_t *size
);

/**
 * @brief Free all memory owned by a gradido transaction.
 *
 * Releases the signature map array, the one allocation the transaction owns; the bytes its
 * views point at stay where they are. The transaction dissolves back to a clean state, ready for
 * reuse or destruction.
 *
 * @param[in/out] tx        Gradido transaction to free.
 * @param[in]     allocator Memory allocator used for allocating memory.
 */
void grdw_gradido_transaction_free(grdw_gradido_transaction *tx, arnm *allocator);

/** @} */

#ifdef __cplusplus
}
#endif

#endif // GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_GRADIDO_TRANSACTION_H
