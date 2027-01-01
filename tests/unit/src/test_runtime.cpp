#include "../terminal_colors.h"
#include "arnm/arena.h"
#include "arnm/mono_timer.h"
#include "gradido_blockchain_core/crypto/sign.h"
#include "gradido_blockchain_core/data/runtime/complete_transaction.h"
#include "gradido_blockchain_core/data/timestamp.h"
#include "gradido_blockchain_core/data/wire/basic_types.h"
#include "gradido_blockchain_core/data/wire/confirmed_transaction.h"
#include "gradido_blockchain_core/data/wire/gradido_transaction.h"
#include "gradido_blockchain_core/data/wire/hiero.h"
#include "gradido_blockchain_core/data/wire/ledger_anchor.h"
#include "gradido_blockchain_core/data/wire/transaction_body.h"
#include "gradido_blockchain_core/error_details.h"
#include "gradido_blockchain_core/interactions/validate/context.h"
#include "gradido_blockchain_core/mapping/json_from_runtime.h"
#include "gradido_blockchain_core/mapping/runtime_from_json.h"
#include "gradido_blockchain_core/mapping/runtime_from_wire.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_blockchain_core/utils/version.h"
#include "key_pairs.h"

#include "memory_limit.h"
#include "sodium.h"
#include <assert.h>
#include <gtest/gtest.h>
#include <string.h>
#include <vector>

// Confirmed Gradido Transaction
constexpr auto confirmedCommunityRootTransactionBase64 =
    "CHkS3gEKZgpkCiCBZwMplGmI7fRR9MQkaR2Dz1qQQ5BCiC1btyJD71Ue9BJAtT7yJ8kBub5BCxCDG5wZ8s/"
    "dFKf2ystCXQQc4lZnkZmffBwTO6Udq5LupPfaAbvyFIt7942U+"
    "kHiuF52wokQChJ0WmYKIIFnAymUaYjt9FH0xCRpHYPPWpBDkEKILVu3IkPvVR70EiDX46igkKpEhzJG9cas/Bf/"
    "dO4XT1bnvSpV/7gQQfbbHRogrYcHSiqkvALTeX+7Q8iyvm7dbLHWNEqUD8UovOHhMLISBgiAzLn/BRiIgAwaBgjC8rn/"
    "BSCIgAwqIGHF/azvYntEu9pwC3bmSL61/"
    "Ob0pLcCTWspFwaJb4Q7MhQaEAoKCIDMuf8FELeVERICGHkIAjo3CiDbDtYSWhTwMKvtG/"
    "yDHgohjPn6v87n7NWBwMDniPAXxxCQThoQAZ4sMaMDdcCUHvNcWeT5eA==";

static const uint8_t community_uuid[16] = {0x01, 0x9e, 0x2c, 0x31, 0xa3, 0x03, 0x75, 0xc0,
                                           0x94, 0x1e, 0xf3, 0x5c, 0x59, 0xe4, 0xf9, 0x78};

static arnm_memory_block fromBase64(
    const char *base64String, size_t size, int variant = sodium_base64_VARIANT_ORIGINAL
) {
  arnm_memory_block result{};
  size_t binSize = (size / 4) * 3;

  uint8_t *buffer = (uint8_t *)malloc(binSize);
  if (!buffer) { return result; }
  size_t resultBinSize = 0;
  const char *firstInvalidByte = nullptr;
  auto convertResult = sodium_base642bin(
      buffer, binSize, base64String, size, nullptr, &resultBinSize, &firstInvalidByte, variant
  );
  if (0 != convertResult) {
    printf("invalid base64: error at: %lld\n", firstInvalidByte - base64String);
  }
  if (resultBinSize < binSize) {
    result.data = (uint8_t *)malloc(resultBinSize);
    if (!result.data) { return result; }
    memcpy(result.data, buffer, resultBinSize);
    free(buffer);
  } else {
    result.data = buffer;
  }
  result.size = resultBinSize;
  return result;
}

TEST(RuntimeTest, ConfirmedTransaction_Decode_ToRuntime_CommunityRoot) {
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 2048), ARNM_SUCCESS);

  grdw_confirmed_transaction confirmed_tx;
  grdw_confirmed_transaction_init(&confirmed_tx);
  auto base64 = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  ASSERT_EQ(grdw_confirmed_transaction_decode(&confirmed_tx, &base64, &mem), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  ASSERT_EQ(
      grdw_transaction_body_decode(&body, &confirmed_tx.transaction.body_bytes, &mem), ARNM_SUCCESS
  );
  grdr_complete_transaction tx;
  grdr_complete_transaction_init(&tx);
  ASSERT_EQ(
      grdm_complete_transaction_from_wire(&tx, &body, &confirmed_tx, community_uuid), ARNM_SUCCESS
  );

  // the runtime transaction carries an arena of its own, the wire decode borrowed this one, and
  // fromBase64 hands back malloc'd bytes -- three owners, three releases
  grdr_complete_transaction_release(&tx);
  free(base64.data);
  arnm_release(&mem);
}

// The wire decode inside init_from_protobuf leaves views into the caller's scratch buffer. The
// runtime transaction has to copy what it keeps into its own arena, or the caller's next use of
// that buffer rewrites its signatures and body bytes underneath it.
TEST(RuntimeTest, InitFromProtobufOwnsItsBytesOnceTheScratchIsReused) {
  auto bin = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  std::vector<uint64_t> scratch(1024);
  const auto scratch_bytes = reinterpret_cast<uint8_t *>(scratch.data());
  const uint32_t scratch_size = static_cast<uint32_t>(scratch.size() * sizeof(uint64_t));
  grdr_complete_transaction tx;
  grdr_complete_transaction_init(&tx);
  ASSERT_EQ(
      grdr_complete_transaction_init_from_protobuf(
          &tx, bin.data, bin.size, community_uuid, scratch_bytes, scratch_size
      ),
      ARNM_SUCCESS
  );
  memset(scratch_bytes, 0xAA, scratch_size);

  // the same message decoded once more, into an arena nobody touches
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 8192), ARNM_SUCCESS);
  grdw_confirmed_transaction wire;
  grdw_confirmed_transaction_init(&wire);
  ASSERT_EQ(grdw_confirmed_transaction_decode(&wire, &bin, &mem), ARNM_SUCCESS);

  ASSERT_EQ(tx.signature_pairs_count, 1u);
  EXPECT_EQ(
      0, memcmp(
             tx.signature_pairs[0].public_key, wire.transaction.sig_map[0].public_key,
             SIGN_PUBLIC_KEY_SIZE
         )
  );
  EXPECT_EQ(
      0, memcmp(
             tx.signature_pairs[0].signature, wire.transaction.sig_map[0].signature,
             SIGN_SIGNATURE_SIZE
         )
  );
  ASSERT_EQ(tx.body_bytes.size, wire.transaction.body_bytes.size);
  EXPECT_EQ(0, memcmp(tx.body_bytes.data, wire.transaction.body_bytes.data, tx.body_bytes.size));

  grdr_complete_transaction_release(&tx);
  arnm_release(&mem);
  free(bin.data);
}

// The recommended scratch is enough for a real transaction, and a length whose recommendation
// would not fit in 32 bits is refused rather than wrapped into a small buffer.
TEST(RuntimeTest, ScratchSizeIsEnoughAndNeverWraps) {
  auto bin = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  uint32_t scratch_size = 0;
  ASSERT_EQ(grdr_complete_transaction_scratch_size(bin.size, &scratch_size), ARNM_SUCCESS);
  EXPECT_EQ(scratch_size % 8u, 0u);
  std::vector<uint64_t> scratch(scratch_size / sizeof(uint64_t));
  grdr_complete_transaction tx;
  grdr_complete_transaction_init(&tx);
  EXPECT_EQ(
      grdr_complete_transaction_init_from_protobuf(
          &tx, bin.data, bin.size, community_uuid, reinterpret_cast<uint8_t *>(scratch.data()),
          scratch_size
      ),
      ARNM_SUCCESS
  );
  grdr_complete_transaction_release(&tx);
  free(bin.data);

  uint32_t untouched = 3;
  EXPECT_EQ(
      grdr_complete_transaction_scratch_size(UINT32_MAX / 2u, &untouched),
      ARNM_ERROR_ARITHMETIC_OVERFLOW
  );
  EXPECT_EQ(untouched, 3u);
  EXPECT_EQ(grdr_complete_transaction_scratch_size(1, nullptr), ARNM_ERROR_NULL_POINTER);
}

TEST(RuntimeTest, ConfirmedTransaction_Decode_ToRuntime_ToJson_AndBack) {
  // one arena for the wire decode, the JSON document, the rendered text and the parse of it
  // again -- generous on purpose, so the test measures the mapping and not the ground it stands
  // on
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 64 * 1024), ARNM_SUCCESS);

  grdw_confirmed_transaction confirmed_tx;
  grdw_confirmed_transaction_init(&confirmed_tx);
  auto base64 = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  ASSERT_EQ(grdw_confirmed_transaction_decode(&confirmed_tx, &base64, &mem), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  ASSERT_EQ(
      grdw_transaction_body_decode(&body, &confirmed_tx.transaction.body_bytes, &mem), ARNM_SUCCESS
  );
  grdr_complete_transaction tx;
  grdr_complete_transaction_init(&tx);
  ASSERT_EQ(
      grdm_complete_transaction_from_wire(&tx, &body, &confirmed_tx, community_uuid), ARNM_SUCCESS
  );

  // the JSON pair is exercised in full on built fixtures in test_json; what is checked here is
  // that a transaction which really came off the wire survives the same passage -- the arrays,
  // the memos and the body bytes are the ones protobuf produced, not the ones a test chose
  arnm_memory_block text{};
  const auto written =
      grdm_json_from_complete_transaction(&text, &tx, &mem, ARNM_JSON_WRITE_DEFAULT);
  ASSERT_TRUE(ARNM_SUCCESS == written || ARNM_WARNING_ARENA_MEMORY_NOT_RECLAIMED == written)
      << grd_result_to_string(written);

  grdr_complete_transaction from_json;
  grdr_complete_transaction_init(&from_json);
  ASSERT_EQ(
      grdm_complete_transaction_from_json(&from_json, (const char *)text.data, text.size - 1, &mem),
      ARNM_SUCCESS
  );

  EXPECT_EQ(tx.tx_nr, from_json.tx_nr);
  EXPECT_EQ(tx.transaction_type, from_json.transaction_type);
  EXPECT_EQ(tx.cross_group_type, from_json.cross_group_type);
  EXPECT_EQ(tx.confirmed_at.seconds, from_json.confirmed_at.seconds);
  EXPECT_EQ(tx.created_at.seconds, from_json.created_at.seconds);
  EXPECT_EQ(tx.ledger_anchor.type, from_json.ledger_anchor.type);
  EXPECT_EQ(0, memcmp(tx.tx_community_uuid, from_json.tx_community_uuid, ARNM_UUID_BINARY_SIZE));
  EXPECT_EQ(0, memcmp(tx.tx_running_hash, from_json.tx_running_hash, GENERIC_HASH_SIZE));
  EXPECT_EQ(
      0, memcmp(
             tx.community_root.public_key, from_json.community_root.public_key, SIGN_PUBLIC_KEY_SIZE
         )
  );
  EXPECT_EQ(tx.account_balances_count, from_json.account_balances_count);
  EXPECT_EQ(tx.encrypted_memos_count, from_json.encrypted_memos_count);
  EXPECT_EQ(tx.signature_pairs_count, from_json.signature_pairs_count);
  ASSERT_EQ(tx.body_bytes.size, from_json.body_bytes.size);
  EXPECT_EQ(0, memcmp(tx.body_bytes.data, from_json.body_bytes.data, tx.body_bytes.size));

  grdr_complete_transaction_release(&from_json);
  grdr_complete_transaction_release(&tx);
  free(base64.data);
  arnm_release(&mem);
}

// --- signatures in the validation ----------------------------------------------------------------

// A transaction that passes every check of its own, signed by two keys. The pointers lead into
// this fixture, so the transaction is never released.
class ValidateSignatures : public ::testing::Test {
protected:
  void SetUp() override {
    grdr_complete_transaction_init(&tx);
    tx.tx_nr = 1;
    tx.created_at.seconds = tx.confirmed_at.seconds = 1800000000;
    memset(tx.tx_community_uuid, 1, sizeof(tx.tx_community_uuid));
    tx.ledger_anchor.type = GRDT_LEDGER_ANCHOR_HIERO_TRANSACTION_ID;
    tx.cross_group_type = GRDT_CROSS_GROUP_LOCAL;
    tx.body_bytes = {body, sizeof(body)};
    tx.signature_pairs = pairs;
    tx.signature_pairs_count = 2;
    for (uint8_t i = 0; i < 2; ++i) {
      const uint8_t seed[SIGN_SEED_SIZE] = {(uint8_t)(i + 1)};
      grdc_sign_key_pair keyPair;
      ASSERT_EQ(grdc_sign_key_pair_generate_from_seed(&keyPair, seed, sizeof(seed)), ARNM_SUCCESS);
      memcpy(pairs[i].public_key, keyPair.public_key, SIGN_PUBLIC_KEY_SIZE);
      ASSERT_EQ(
          grdc_sign_key_pair_sign(pairs[i].signature, &keyPair, body, sizeof(body)), ARNM_SUCCESS
      );
    }
  }

  void expect(bool enableVerify, grdi_validate_result_type result, const char *message) {
    grd_error_details details;
    ASSERT_EQ(grd_error_details_init(&details, nullptr), ARNM_SUCCESS);
    EXPECT_EQ(grdi_validate_complete_transaction_flat_options(&tx, enableVerify, &details), result);
    EXPECT_STREQ(grd_error_details_get_message(&details), message);
    grd_error_details_release(&details);
  }

  grdr_complete_transaction tx;
  grdw_signature_pair pairs[2];
  uint8_t body[5] = {1, 2, 3, 4, 5};
};

TEST_F(ValidateSignatures, ValidOnesPass) {
  expect(true, GRDI_VALIDATE_SUCCESS, nullptr);
  expect(false, GRDI_VALIDATE_SUCCESS, nullptr);
}

TEST_F(ValidateSignatures, EveryPairIsVerifiedButOnlyWhenAsked) {
  for (grdw_signature_pair &pair : pairs) {
    pair.signature[0] ^= 1;
    expect(true, GRDI_VALIDATE_CRYPTO_SIGN_INVALID, "one of the signatures cannot be verified");
    expect(false, GRDI_VALIDATE_SUCCESS, nullptr);
    pair.signature[0] ^= 1;
  }
}

TEST_F(ValidateSignatures, AChangedBodyIsRejected) {
  body[4] ^= 1;
  expect(true, GRDI_VALIDATE_CRYPTO_SIGN_INVALID, "one of the signatures cannot be verified");
}

TEST_F(ValidateSignatures, AnotherKeyIsRejected) {
  memcpy(pairs[0].public_key, pairs[1].public_key, SIGN_PUBLIC_KEY_SIZE);
  expect(true, GRDI_VALIDATE_CRYPTO_SIGN_INVALID, "one of the signatures cannot be verified");
}

TEST_F(ValidateSignatures, BlankKeyOrSignatureIsRejectedWithoutVerifying) {
  const grdw_signature_pair filled = pairs[1];
  memset(pairs[1].public_key, 0, SIGN_PUBLIC_KEY_SIZE);
  expect(false, GRDI_VALIDATE_INVALID_FIELD, "empty public key in signature map");
  pairs[1] = filled;
  memset(pairs[1].signature, 0, SIGN_SIGNATURE_SIZE);
  expect(false, GRDI_VALIDATE_INVALID_FIELD, "empty signature in signature map");
}
