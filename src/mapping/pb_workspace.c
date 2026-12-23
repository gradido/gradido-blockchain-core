#include "pb_workspace.h"

#include "arnm/arena.h"

#include "pbtools.h"

#include <stdbool.h>
#include <stdint.h>

arnm_result grdm_pb_workspace_take(
    arnm_memory_block *workspace, uint64_t estimate, arnm *allocator
) {
  if (!workspace || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  // a default mode allocator has no arena to lend, and pbtools cannot work out of malloc here
  if (!arnm_is_arena(allocator) || !estimate) { return ARNM_ERROR_INVALID_PARAM; }
  // An arena with nothing left is out of memory, not a bad argument. Left to arnm_alloc it
  // would arrive as a zero sized request and come back as INVALID_PARAM, sending the caller to
  // inspect arguments that were all correct.
  const uint32_t remaining = arnm_arena_remaining(allocator);
  if (!remaining) { return ARNM_ERROR_OUT_OF_MEMORY; }
  const uint32_t size = estimate < remaining ? (uint32_t)estimate : remaining;
  return arnm_memory_block_alloc(workspace, size, allocator);
}

bool grdm_pb_workspace_grow(arnm_memory_block *workspace, arnm *allocator) {
  if (!workspace || !allocator) { return false; }
  const uint32_t remaining = arnm_arena_remaining(allocator);
  if (!remaining) { return false; }
  // the workspace is the arena's tail, so this grows it in place over everything behind it
  return ARNM_SUCCESS ==
         arnm_memory_block_realloc(workspace, workspace->size + remaining, allocator);
}

arnm_result grdm_pb_decode_finish(
    arnm_memory_block *workspace,
    int used_bytes,
    int decoded_bytes,
    uint32_t source_size,
    arnm *allocator
) {
  if (!workspace || !allocator) { return ARNM_ERROR_NULL_POINTER; }
  // pbtools counts its heap position in int; a negative one would mean the generated code lost
  // track of its own buffer, so nothing here is trustworthy enough to keep decoding
  if (used_bytes < 0) { return ARNM_ERROR_INVALID_STATE; }

  // Out of workspace keeps it whole. Shrunk, it would free room that grdm_pb_workspace_grow()
  // reads as a larger workspace on offer, and a message the whole arena cannot hold would be
  // decoded again and again without end.
  if (PBTOOLS_OUT_OF_MEMORY == -decoded_bytes) { return ARNM_ERROR_OUT_OF_MEMORY; }

  // the tail beyond what pbtools wrote goes back. A buried block cannot move its bytes and
  // keeps its recorded size, which is a finished resize, not a failure.
  arnm_result result = arnm_memory_block_realloc(workspace, (uint32_t)used_bytes, allocator);
  if (ARNM_SUCCESS != result && ARNM_WARNING_ARENA_MEMORY_NOT_RECLAIMED != result) {
    return result;
  }

  // a decode that stopped early or ran past the end read a message that contradicts its length
  if (decoded_bytes < 0 || (uint32_t)decoded_bytes != source_size) {
    return ARNM_ERROR_DECODE_FAILED;
  }
  return ARNM_SUCCESS;
}
