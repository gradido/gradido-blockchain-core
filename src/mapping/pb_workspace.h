#ifndef GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_WORKSPACE_H
#define GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_WORKSPACE_H

#include "arnm/memory.h"
#include "arnm/memory_block.h"
#include "arnm/result.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * @file
 * @brief The half of a wire decode or encode that does not depend on the message type.
 *
 * Internal mapping helper, used by the decoders and encoders in `src/data/wire`; not part of
 * the public API.
 *
 * pbtools allocates from a buffer it is handed rather than from the heap. Every wire decoder
 * runs the same course: take a workspace sized by an estimate, let the generated code
 * work in it, and when the estimate fell short, grow the workspace to all that is left of the
 * arena and run once more. It then hands the unused tail back and translates pbtools' answer
 * into an @ref arnm_result. The workspace stays, because the decoded wire struct points into it.
 *
 * **The estimate.** Measured over the 48 763 transactions of a gradido_node block file,
 * decoding needs the message size plus 109 to 333 bytes. pbtools copies every bytes field into
 * its heap, which is the size term; the structs of the messages and their alignment are the
 * rest, and depend on how many repeated elements arrive, not on their values. Not one of those
 * 97 526 decodes needed the second run.
 *
 * **Encoders take everything that is left** (an estimate of `UINT64_MAX`) and give it back
 * before they return. Their need is only structs, 56 to 392 bytes in the same file, and sizing
 * the workspace for it was measured: 1 to 3 percent more instructions per encode for a workspace
 * that is gone afterwards either way.
 *
 * An estimate is a guess and not a bound: an empty repeated element costs 2 bytes on the wire
 * and 48 or more as a struct, so a message built to be expensive outgrows any linear estimate
 * that is useful for real ones. Hence the second run, which costs one more pass for a message
 * that real data never sends.
 *
 * @note **A failing decode keeps its workspace on purpose.** These decoders are meant to run on
 * a static arena that the caller resets after the call, so nothing is lost — and what pbtools
 * managed to write before it gave up is exactly what someone wants to read when a message will
 * not decode. Releasing it on the error paths looks tidier and destroys the evidence. It has
 * been proposed more than once; the answer is still no. Running out of the estimated workspace
 * is not a failure of that kind: the workspace grows in place and the run starts over.
 *
 * @whisper Measure the vessel by the water, keep the sea within reach
 */

/**
 * Workspace slack of a decode on top of the message size: the largest struct overhead measured
 * was 333 bytes, the rest is headroom for transaction types and repeated counts not yet seen.
 */
#define GRDM_PB_DECODE_SLACK 512u

/**
 * @brief Claim a workspace for pbtools, as large as estimated or as large as there is room for.
 *
 * @param[out]    workspace Receives the block; untouched on failure.
 * @param[in]     estimate  Bytes the caller expects pbtools to need; 64 bits so a size plus
 *                          its slack cannot wrap. Capped at what the arena has left, and
 *                          rounded up to a multiple of 8 by the arena.
 * @param[in,out] allocator Arena to draw from; must not be NULL and must be in arena mode.
 * @retval ARNM_SUCCESS              Workspace claimed.
 * @retval ARNM_ERROR_INVALID_PARAM  @p allocator is in default mode and has nothing to lend, or
 *                                   @p estimate is 0.
 * @retval ARNM_ERROR_OUT_OF_MEMORY  The arena is already full.
 */
arnm_result grdm_pb_workspace_take(
    arnm_memory_block *workspace, uint64_t estimate, arnm *allocator
);

/**
 * @brief After a run ran out of workspace: give it back and take everything that is left.
 *
 * The workspace has to be the arena's most recent block, as it is right after a run, so giving
 * it back really returns its bytes.
 *
 * @param[in,out] workspace Block from grdm_pb_workspace_take(); replaced by the larger one.
 * @param[in,out] allocator Allocator the workspace came from.
 * @return true when @p workspace now holds more room than before and the run is worth
 *         repeating; false when it already had everything, or the larger block could not be
 *         taken — then @p workspace is left as it was, still allocated.
 */
bool grdm_pb_workspace_grow(arnm_memory_block *workspace, arnm *allocator);

/**
 * @brief Return the unused tail of the workspace and judge what pbtools reported.
 *
 * Shrinking the workspace to what was actually written is the last step of a decode; an arena
 * that refuses it leaves address and recorded size in place, which is a completed resize and
 * not a failure — the block still knows the size it must be released with.
 *
 * @param[in,out] workspace     Block from grdm_pb_workspace_take(); shrunk in place.
 * @param[in]     used_bytes    Bytes pbtools wrote, i.e. `proto->base.heap_p->pos`.
 * @param[in]     decoded_bytes What the generated decode returned: bytes consumed, or a
 *                              negated PBTOOLS_* code.
 * @param[in]     source_size   Bytes handed in. A decode that consumed a different number read
 *                              a message that does not match its own length.
 * @param[in,out] allocator     Allocator the workspace came from.
 * @retval ARNM_SUCCESS              Decode complete and consistent.
 * @retval ARNM_ERROR_OUT_OF_MEMORY  pbtools ran out of workspace; it is left at full size, so
 *                                   grdm_pb_workspace_grow() sees only what is truly left.
 * @retval ARNM_ERROR_DECODE_FAILED  Malformed message, or a length that does not add up.
 * @retval Anything arnm_realloc() reports as an error.
 */
arnm_result grdm_pb_decode_finish(
    arnm_memory_block *workspace,
    int used_bytes,
    int decoded_bytes,
    uint32_t source_size,
    arnm *allocator
);

#endif // GRADIDO_BLOCKCHAIN_CORE_SRC_MAPPING_PB_WORKSPACE_H
