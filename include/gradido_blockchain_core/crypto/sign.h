#ifndef GRADIDO_BLOCKCHAIN_CORE_CRYPTO_SIGN_H
#define GRADIDO_BLOCKCHAIN_CORE_CRYPTO_SIGN_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_SODIUM

#include "gradido_blockchain_core/const.h"
#include "gradido_blockchain_core/result.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @defgroup crypto Cryptographic Primitives */
/** @defgroup grdc_sign grdc_sign
 *  @ingroup crypto
 *  @brief Ed25519 key pair management with SLIP-10 hierarchical derivation
 *  @{
 */

/**
 * @brief Ed25519 key pair with SLIP-10 hierarchical derivation support.
 *
 * Holds the cryptographic seed, public key, private key, and chain code
 * required for Ed25519 signature operations and SLIP-10 deterministic key
 * derivation. The union allows flexible access to either the seed+public key
 * components or the full private key, while the chain code enables hierarchical
 * derivation paths.
 *
 * The structure flows from a single entropy source through branching derivation
 * paths, each maintaining cryptographic isolation through the chain code.
 *
 * @var seed           32-byte entropy seed for key generation.
 * @var public_key     32-byte Ed25519 public key.
 * @var private_key    64-byte Ed25519 private key (seed + public key).
 * @var chain_code     32-byte chain code for SLIP-10 derivation.
 */
typedef struct grdc_sign_key_pair {
  union {
    struct {
      uint8_t seed[SIGN_SEED_SIZE];
      uint8_t public_key[SIGN_PUBLIC_KEY_SIZE];
    };
    uint8_t private_key[SIGN_PRIVATE_KEY_SIZE];
  };
  uint8_t chain_code[SIGN_CHAIN_CODE_SIZE];
} grdc_sign_key_pair;

/**
 * @brief Initialize an Ed25519 key pair to zero.
 *
 * Clears all fields of the key pair structure, setting seed, public key,
 * private key, and chain code to zero. This prepares the structure for
 * subsequent key generation or derivation operations.
 *
 * The structure settles into a neutral state, ready to receive cryptographic
 * life from entropy.
 *
 * @param[out] sign_key_pair  Pointer to the key pair to initialize. Must not be NULL.
 */
void grdc_sign_key_pair_init(grdc_sign_key_pair *sign_key_pair);

/**
 * @brief Generate an Ed25519 key pair from a seed using SLIP-10.
 *
 * Derives the master Ed25519 key pair from a seed following SLIP-10
 * specification. The seed must be at least 16 bytes and at most 64 bytes.
 * Generates the private key, public key, and chain code from the entropy
 * source. The output key pair can serve as the root for hierarchical
 * derivation.
 *
 * From a single seed of entropy, a tree of cryptographic identities emerges,
 * each branch deterministic yet isolated.
 *
 * @param[out] sign_key_pair  Pointer to the key pair to populate. Must not be NULL.
 * @param[in]  seed          Input seed bytes. Must not be NULL.
 * @param[in]  seed_size     Size of the seed in bytes, @ref SIGN_SEED_MIN_SIZE to
 *                           @ref SIGN_SEED_MAX_SIZE. The range is SLIP-10's and is enforced.
 * @retval ARNM_SUCCESS             Master key pair derived from the seed.
 * @retval ARNM_ERROR_NULL_POINTER  @p sign_key_pair or @p seed is NULL.
 * @retval ARNM_ERROR_INVALID_PARAM @p seed_size lies outside 16 to 64 bytes.
 * @whisper From one seed, a forest of keys
 */
arnm_result grdc_sign_key_pair_generate_from_seed(
    grdc_sign_key_pair *sign_key_pair, const uint8_t *seed, const size_t seed_size
);

/**
 * @brief Copy the Ed25519 public key in SLIP-10 format.
 *
 * Extracts the 32-byte Ed25519 public key from the key pair and copies it
 * into the output buffer with a leading 0x00 byte prefix, resulting in a
 * 33-byte SLIP-10 encoded public key. The prefix indicates the key type
 * in SLIP-10 serialization.
 *
 * The public key emerges from its private counterpart, wearing its SLIP-10
 * identifier like a signature of origin.
 *
 * @param[out] slip10_public_key  Output buffer of 33 bytes (SIGN_PUBLIC_KEY_SIZE + 1). Must not
 * be NULL.
 * @param[in]  sign_key_pair     Source key pair containing the public key. Must not be NULL.
 * @retval ARNM_SUCCESS             Public key copied, prefix included.
 * @retval ARNM_ERROR_NULL_POINTER  @p slip10_public_key or @p sign_key_pair is NULL.
 */
arnm_result grdc_sign_key_pair_copy_slip10_public_key(
    uint8_t slip10_public_key[SIGN_PUBLIC_KEY_SIZE + 1], const grdc_sign_key_pair *sign_key_pair
);

/**
 * @brief Derive a child key pair using SLIP-10 hierarchical derivation.
 *
 * Derives a child Ed25519 key pair from a parent key pair at the specified
 * index using SLIP-10 HMAC-based key derivation. The index determines the
 * derivation path branch. It will always be hardened, so it must stay below 0x80000000.
 * The output and parent may point to the same memory,
 * allowing in-place derivation.
 *
 * Each child branches from its parent along a numbered path, carrying forward
 * the chain of cryptographic descent while maintaining isolation from siblings.
 *
 * @param[out] sign_key_pair         Derived child key pair. Must not be NULL.
 * @param[in]  sign_parent_key_pair  Parent key pair for derivation. Must not be NULL.
 * @param[in]  index                 Derivation index (32-bit unsigned) < 0x80000000.
 * @retval ARNM_SUCCESS             Child key pair derived.
 * @retval ARNM_ERROR_NULL_POINTER  @p sign_key_pair or @p sign_parent_key_pair is NULL.
 * @retval ARNM_ERROR_INVALID_PARAM @p index has the hardening bit set. The function sets
 *                                     it itself, so the caller passes the plain index.
 * @whisper A child grows from its parent's branch
 */
arnm_result grdc_sign_key_pair_derive(
    grdc_sign_key_pair *sign_key_pair,
    const grdc_sign_key_pair *sign_parent_key_pair,
    const uint32_t index
);

/**
 * @brief Derive a user-specific child key pair from a parent.
 *
 * Derives a child Ed25519 key pair specifically for a user identified by UUID.
 * The UUID serves as the derivation index material, ensuring each user receives
 * a unique cryptographic identity derived from the parent key. This enables
 * per-user key isolation within a hierarchical structure.
 *
 * The UUID seeds a unique path for each user, their cryptographic identity
 * flowing from the parent through the identifier of their existence.
 *
 * @param[out] sign_key_pair  Derived user-specific key pair. Must not be NULL.
 * @param[in]  sign_parent_key Parent key pair for derivation. Must not be NULL.
 * @param[in]  uuid            16-byte UUID. Must not be NULL.
 * @retval ARNM_SUCCESS             User key pair derived.
 * @retval ARNM_ERROR_NULL_POINTER  @p sign_key_pair, @p sign_parent_key or @p uuid is NULL.
 * @whisper Each user walks their own path
 */
arnm_result grdc_sign_key_pair_derive_uuid(
    grdc_sign_key_pair *sign_key_pair,
    const grdc_sign_key_pair *sign_parent_key,
    const uint8_t uuid[ARNM_UUID_BINARY_SIZE]
);

/**
 * @brief Derive an account child key from community seed and user UUID.
 *
 * Performs a full derivation path starting from the community root seed,
 * deriving through the user UUID to arrive at a specific account key. The
 * account_index selects the account within the user's hierarchy, starting
 * from 1. This combines community, user, and account context into a single
 * deterministic key.
 *
 * From the community's root seed, through the user's identifier, to the
 * numbered account—a complete descent from collective to individual.
 *
 * @param[out] sign_key_pair       Derived account key pair. Must not be NULL.
 * @param[in]  community_root_seed    32-byte community root seed. Must not be NULL.
 * @param[in]  user_uuid              16-byte UUID identifying the user. Must not be NULL.
 * @param[in]  account_index          Account index starting from 1.
 * @retval ARNM_SUCCESS             Account key pair derived.
 * @retval ARNM_ERROR_NULL_POINTER  @p sign_key_pair, @p community_root_seed or
 *                                     @p user_uuid is NULL.
 * @retval ARNM_ERROR_INVALID_PARAM @p account_index is 0.
 * @retval Anything grdc_sign_key_pair_derive() returns on the way.
 * @whisper From community to user to account, the path unfolds
 */
arnm_result grdc_sign_key_pair_derive_account_from_community(
    grdc_sign_key_pair *sign_key_pair,
    const uint8_t community_root_seed[SIGN_SEED_SIZE],
    const uint8_t user_uuid[ARNM_UUID_BINARY_SIZE],
    const uint32_t account_index
);

/**
 * @brief Sign a message with an Ed25519 key pair.
 *
 * Writes the detached 64-byte signature over the raw message bytes, as RFC 8032 describes pure
 * Ed25519: the message is not hashed beforehand. The same key and the same message always settle
 * into the same signature, no randomness flows in.
 *
 * @param[out] signature      Output buffer of 64 bytes (SIGN_SIGNATURE_SIZE). Must not be NULL and
 *                            must not overlap @p message. Left untouched on failure.
 * @param[in]  sign_key_pair  Key pair to sign with, seed and public key both filled and belonging
 *                            together, as generation and derivation leave them. Not checked.
 *                            Must not be NULL.
 * @param[in]  message        Bytes to sign. May be NULL only if @p message_size is 0.
 * @param[in]  message_size   Size of the message in bytes, 0 is valid.
 * @retval ARNM_SUCCESS             Signature written.
 * @retval ARNM_ERROR_NULL_POINTER  @p signature or @p sign_key_pair is NULL, or @p message is NULL
 *                                  while @p message_size is not 0.
 * @whisper A word given, and the hand that gave it
 */
arnm_result grdc_sign_key_pair_sign(
    uint8_t signature[SIGN_SIGNATURE_SIZE],
    const grdc_sign_key_pair *sign_key_pair,
    const uint8_t *message,
    uint32_t message_size
);

/**
 * @brief Verify a detached Ed25519 signature.
 *
 * Checks the signature over the raw message bytes against the public key, the counterpart of
 * grdc_sign_key_pair_sign(). Message, signature and key converge only if none of them changed by
 * a single bit since signing.
 *
 * @param[in] signature     64-byte signature (SIGN_SIGNATURE_SIZE).
 * @param[in] public_key    32-byte Ed25519 public key (SIGN_PUBLIC_KEY_SIZE), without the SLIP-10
 *                          prefix.
 * @param[in] message       Signed bytes. May be NULL only if @p message_size is 0.
 * @param[in] message_size  Size of the message in bytes, 0 is valid.
 * @retval true   The signature is valid for this message and public key.
 * @retval false  The signature does not match, @p signature or @p public_key is NULL, or
 *                @p message is NULL while @p message_size is not 0.
 * @whisper The trace leads back to the hand that left it
 */
bool grdc_sign_verify(
    const uint8_t signature[SIGN_SIGNATURE_SIZE],
    const uint8_t public_key[SIGN_PUBLIC_KEY_SIZE],
    const uint8_t *message,
    uint32_t message_size
);

/** @} */

#endif // USE_SODIUM

#ifdef __cplusplus
}
#endif

#endif // GRADIDO_BLOCKCHAIN_CORE_CRYPTO_SIGN_H
