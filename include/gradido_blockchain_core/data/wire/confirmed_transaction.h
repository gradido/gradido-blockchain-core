#ifndef GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_CONFIRMED_TRANSACTION_H
#define GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_CONFIRMED_TRANSACTION_H

#include "arnm/memory_block.h"
#include "basic_types.h"
#include "gradido_blockchain_core/const.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_transaction.h"
#include "ledger_anchor.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup grdw_confirmed_transaction grdw_confirmed_transaction
 *  @ingroup wire
 *  @brief Confirmed transaction with ledger state and account balances
 *  @{
 */

/**
 * @brief Transaction confirmed by the network with ledger state snapshot.
 *
 * Contains the confirmed transaction, its ID, confirmation timestamp, running hash,
 * ledger anchor, and the resulting account balances. The transaction has settled
 * into the blockchain, carrying the state after consensus.
 *
 */
typedef struct grdw_confirmed_transaction {
  //! Unique Transaction Nr of the confirmed transaction (auto increment, without holes)
  uint64_t id;
  //! The gradido transaction that was confirmed
  grdw_gradido_transaction transaction;
  //! Timestamp when the transaction reached consensus in hiero blockchain, may be earlier then
  //! created_at
  grdd_timestamp confirmed_at;
  //! hash of this transaction, including runnning_hash from previous transaction (id - 1 )
  uint8_t running_hash[GENERIC_HASH_SIZE];
  //! Ledger anchor linking to the hiero transaction id oder db id on imported legacy transactions
  grdw_ledger_anchor ledger_anchor;
  //! Array of account balances after the transaction applied, account which where changed from this
  //! transaction
  grdw_account_balance *account_balances;
  //! Number of account balance entries in the array.
  uint8_t account_balances_count;
} grdw_confirmed_transaction;

/**
 * @brief Initialize a confirmed transaction to a clean, empty state.
 *
 * Sets all pointers to null and numeric fields to zero. The transaction emerges
 * ready to receive its confirmation data and ledger state.
 *
 * @param[out] tx  Confirmed transaction to initialize.
 */
void grdw_confirmed_transaction_init(grdw_confirmed_transaction *tx);

/**
 * @brief Reserve memory for a given number of account balance entries.
 *
 * Allocates an array of account balance pointers using the provided allocator.
 * This must be called before any copy_account_balance operations. The array
 * breathes into existence, holding space for balance snapshots.
 *
 * @param[in/out] tx                       Confirmed transaction to reserve balances in.
 * @param[in]     account_balances_count   Number of balance slots to allocate.
 * @param[in]     allocator                Memory allocator for the pointer array.
 * @return                                 ARNM_SUCCESS on success
 *                                         ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough
 * space
 */
arnm_result grdw_confirmed_transaction_reserve_account_balances(
    grdw_confirmed_transaction *tx, uint8_t account_balances_count, arnm *allocator
);

/**
 * @brief Copy an account balance into a reserved slot.
 *
 * Deep-copies the account balance structure into the transaction at the specified
 * index. The caller must have called reserve_account_balances first. The allocator
 * is used for the copy.
 *
 * @param[in/out] tx               Confirmed transaction to receive the balance copy.
 * @param[in]     account_balance  Source account balance to copy from.
 * @param[in]     index            Target slot index.
 * @return                         ARNM_SUCCESS on success, error code on failure.
 */
arnm_result grdw_confirmed_transaction_copy_account_balance(
    grdw_confirmed_transaction *tx, grdw_account_balance *account_balance, uint8_t index
);

/**
 * @brief Decode a confirmed transaction from binary wire format.
 *
 * Parses the binary representation and populates the transaction structure,
 * including the nested gradido transaction, ledger anchor, and all account
 * balances. Requires an area allocator for nested allocations. The binary
 * stream settles into confirmed form.
 *
 * The signatures and `body_bytes` of the inner transaction point into the pbtools workspace
 * this decode leaves in @p allocator, not into @p binary_src: the source may go away right
 * after the call, the arena's contents may not while @p tx is in use.
 *
 * @param[out] tx       Confirmed transaction to populate.
 * @param[in]  binary_src Source memory block containing binary data.
 * @param[in]  allocator Area allocator for nested allocations.
 * @return              ARNM_SUCCESS on success
 *                      ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough space
 * @note                The allocator must be an area allocator; memory is
 *                      not freed individually but as a whole.
 * @whisper             Settlement takes shape
 */
arnm_result grdw_confirmed_transaction_decode(
    grdw_confirmed_transaction *tx, const arnm_memory_block *binary_src, arnm *allocator
);

/**
 * @brief Read the transaction number out of a serialized confirmed transaction, and nothing else.
 *
 * `id` is field 1 of `ConfirmedTransaction`, a single varint at the top level. Finding it takes
 * a walk over the top level fields -- each one's tag, and its length where it has one -- without
 * entering any of them: the gradido transaction, its body, the signatures and the balances are
 * stepped over as the byte runs they are. A store that writes bytes down and keys them by number
 * learns the number this way, instead of from a caller who might pass another.
 *
 * The walk does not assume field 1 comes first, although encoders put it there: it looks at
 * every top level field, and where `id` appears more than once the last one counts, as the
 * protobuf rules for a singular field have it.
 *
 * @param[in]  serialized The `ConfirmedTransaction` bytes; not NULL. An empty block is a message
 *                        with every field at its default.
 * @param[out] out        Receives the number, 0 when the message carries none -- proto3 leaves
 *                        a 0 out, and 0 is no transaction number, so a caller refuses it.
 *                        Untouched on failure.
 * @retval ARNM_SUCCESS             Read, or absent and reported as 0.
 * @retval ARNM_ERROR_NULL_POINTER  An argument is NULL, or @p serialized has a size and no data.
 * @retval ARNM_ERROR_DECODE_FAILED The top level is not well formed: a varint cut off or longer
 *                                  than 64 bits, a length reaching past the end, field number 0,
 *                                  a group or reserved wire type, or field 1 as something other
 *                                  than a varint.
 * @whisper The number read from the spine, the pages left closed
 */
arnm_result grdw_confirmed_transaction_peek_id(const arnm_memory_block *serialized, uint64_t *out);

/**
 * @brief Encode a confirmed transaction into binary wire format.
 *
 * Serializes the confirmed transaction structure, including the gradido
 * transaction, ledger anchor, and all account balances, into a compact binary
 * representation. The encoded form travels across the network, carrying
 * the settled state between nodes.
 *
 * @param[out] binary_dst   Destination memory block for encoded data.
 * @param[out] final_size  Number of bytes written to binary_dst.
 * @param[in]  tx          Confirmed transaction to encode.
 * @param[in]  allocator   Memory allocator for temporary encoding buffers.
 * @return                 ARNM_SUCCESS on success
 *                         ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL if binary_dst is to small
 *                         ARNM_ERROR_OUT_OF_MEMORY if allocator hasn't enough space
 * @whisper                Settlement becomes message
 */
arnm_result grdw_confirmed_transaction_encode(
    arnm_memory_block *binary_dst,
    int *final_size,
    const grdw_confirmed_transaction *tx,
    arnm *allocator
);

/**
 * @brief Exact number of bytes grdw_confirmed_transaction_encode() writes for @p tx.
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
 * @param[in]  tx  The confirmed transaction to measure; not NULL.
 * @param[out] size Receives the byte count; untouched on failure.
 * @retval ARNM_SUCCESS                      Counted.
 * @retval ARNM_ERROR_NULL_POINTER           An argument is NULL.
 * @retval ARNM_ERROR_ARITHMETIC_OVERFLOW    The message would be larger than `UINT32_MAX`.
 */
arnm_result grdw_confirmed_transaction_encoded_size(
    const grdw_confirmed_transaction *tx, uint32_t *size
);

/**
 * @brief Free all memory owned by a confirmed transaction.
 *
 * Releases the account balances array and any nested allocations within the
 * transaction and ledger anchor. The transaction dissolves back to a clean
 * state, ready for reuse or destruction.
 *
 * @param[in/out] tx        Confirmed transaction to free.
 * @param[in]     allocator Memory allocator used for freeing.
 */
void grdw_confirmed_transaction_free(grdw_confirmed_transaction *tx, arnm *allocator);

/** @} */

#ifdef __cplusplus
}
#endif

#endif // GRADIDO_BLOCKCHAIN_CORE_DATA_WIRE_CONFIRMED_TRANSACTION_H
