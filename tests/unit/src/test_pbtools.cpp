#include "../terminal_colors.h"
#include "arnm/arena.h"
#include "arnm/mono_timer.h"
#include "gradido_blockchain_core/data/timestamp.h"
#include "gradido_blockchain_core/data/wire/basic_types.h"
#include "gradido_blockchain_core/data/wire/confirmed_transaction.h"
#include "gradido_blockchain_core/data/wire/gradido_transaction.h"
#include "gradido_blockchain_core/data/wire/hiero.h"
#include "gradido_blockchain_core/data/wire/ledger_anchor.h"
#include "gradido_blockchain_core/data/wire/transaction_body.h"
#include "gradido_blockchain_core/result.h"
#include "gradido_blockchain_core/utils/version.h"
#include "key_pairs.h"

#include "memory_limit.h"
#include "sodium.h"
#include <assert.h>
#include <gtest/gtest.h>
#include <string.h>
#include <vector>

// Transaction Body
// contain only createAt and version string
constexpr auto emptyTransactionBodyBase64 = "CgASCAiAzLn/BRAAGgMzLjMgAA==";
constexpr auto transactionBodyOtherCommunityBase64 = "EgYIgMy5/wUYiIAMKhABniwxowN1wJQe81xZ5Pl4";
constexpr auto communityRootTransactionBodyBase64 =
    "WmYKIIFnAymUaYjt9FH0xCRpHYPPWpBDkEKILVu3IkPvVR70EiDX46igkKpEhzJG9cas/Bf/dO4XT1bnvSpV/"
    "7gQQfbbHRogrYcHSiqkvALTeX+7Q8iyvm7dbLHWNEqUD8UovOHhMLISBgiAzLn/BRiIgAw=";
constexpr auto registerAddressTransactionBodyBase64 =
    "SmoKIPTdOYn3VUt6sy490Lf54Rr86QoYEenR9ncWnrRL9EJyEAEaIGPNFY6lZapL/"
    "RYfuH7yyZBvPXAPm+BzMmX+h3Mv9TcQIiDbDtYSWhTwMKvtG/yDHgohjPn6v87n7NWBwMDniPAXxygBEgYIgMy5/"
    "wUYiIAM";
constexpr auto creationTransactionBodyBase64 = "OkMKOQog2w7WEloU8DCr7Rv8gx4KIYz5+r/"
                                               "O5+"
                                               "zVgcDA54jwF8cQgK3iBBoQAZ4sMaMDdcCUHvNcWeT5eBoGCLjKu"
                                               "f8FChEIAhINSGVsbG8gV29ybGQyABIGCIDMuf8FGIiADA==";
constexpr auto transferTransactionBodyBase64 =
    "MlwKOAog2w7WEloU8DCr7Rv8gx4KIYz5+r/O5+zVgcDA54jwF8cQoI0GGhABniwxowN1wJQe81xZ5Pl4EiAkTSjXzFvo/"
    "o+w2OHRuQ3nYDOGCC15POiHT2NX5uUyrQoRCAISDUhlbGxvIFdvcmxkMgASCgiAzLn/BRC3lREYiIAM";
constexpr auto deferredTransferTransactionBodyBase64 =
    "UmQKXAo4CiDbDtYSWhTwMKvtG/"
    "yDHgohjPn6v87n7NWBwMDniPAXxxCgjQYaEAGeLDGjA3XAlB7zXFnk+XgSICRNKNfMW+j+"
    "j7DY4dG5DedgM4YILXk86IdPY1fm5TKtEgQI7YYBChEIAhINSGVsbG8gV29ybGQyABIKCIDMuf8FELeVERiIgAw=";
constexpr auto redeemDeferredTransferTransactionBodyBase64 =
    "YmAIDxJcCjgKINsO1hJaFPAwq+0b/IMeCiGM+fq/"
    "zufs1YHAwOeI8BfHEKCNBhoQAZ4sMaMDdcCUHvNcWeT5eBIgJE0o18xb6P6PsNjh0bkN52AzhggteTzoh09jV+"
    "blMq0KEQgCEg1IZWxsbyBXb3JsZDIAEgoIgMy5/wUQt5URGIiADA==";
constexpr auto timeoutDeferredTransferTransactionBodyBase64 = "agIIEBIKCIDMuf8FELeVERiIgAw=";

// Gradido Transaction
constexpr auto communityRootTransactionBase64 =
    "CmYKZAoggWcDKZRpiO30UfTEJGkdg89akEOQQogtW7ciQ+9VHvQSQLU+8ifJAbm+"
    "QQsQgxucGfLP3RSn9srLQl0EHOJWZ5GZn3wcEzulHauS7qT32gG78hSLe/"
    "eNlPpB4rhedsKJEAoSdFpmCiCBZwMplGmI7fRR9MQkaR2Dz1qQQ5BCiC1btyJD71Ue9BIg1+OooJCqRIcyRvXGrPwX/"
    "3TuF09W570qVf+4EEH22x0aIK2HB0oqpLwC03l/u0PIsr5u3Wyx1jRKlA/FKLzh4TCyEgYIgMy5/wUYiIAM";
constexpr auto timeoutDeferredTransferTransactionBase64 =
    "EhRqAggQEgoIgMy5/wUQt5URGIiADBoEIBEIAw==";

// Confirmed Gradido Transaction
constexpr auto confirmedCommunityRootTransactionBase64 =
    "CHkS3gEKZgpkCiCBZwMplGmI7fRR9MQkaR2Dz1qQQ5BCiC1btyJD71Ue9BJAtT7yJ8kBub5BCxCDG5wZ8s/"
    "dFKf2ystCXQQc4lZnkZmffBwTO6Udq5LupPfaAbvyFIt7942U+"
    "kHiuF52wokQChJ0WmYKIIFnAymUaYjt9FH0xCRpHYPPWpBDkEKILVu3IkPvVR70EiDX46igkKpEhzJG9cas/Bf/"
    "dO4XT1bnvSpV/7gQQfbbHRogrYcHSiqkvALTeX+7Q8iyvm7dbLHWNEqUD8UovOHhMLISBgiAzLn/BRiIgAwaBgjC8rn/"
    "BSCIgAwqIGHF/azvYntEu9pwC3bmSL61/"
    "Ob0pLcCTWspFwaJb4Q7MhQaEAoKCIDMuf8FELeVERICGHkIAjo3CiDbDtYSWhTwMKvtG/"
    "yDHgohjPn6v87n7NWBwMDniPAXxxCQThoQAZ4sMaMDdcCUHvNcWeT5eA==";

constexpr auto communityUuidHex = "019e2c31a30375c0941ef35c59e4f978";

grdd_timestamp createdAt1 = {.seconds = 1609459200, .nanos = 0};
grdd_timestamp createdAt2 = {.seconds = 1609459200, .nanos = 281271};
grdd_timestamp confirmedAt = {.seconds = 1609464130, .nanos = 0};
grdw_timestamp_seconds targetDate = {.seconds = 1609459000};
constexpr size_t BUFFER_SIZE = 512;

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
    printf("invalid base64: error at: %td\n", firstInvalidByte - base64String);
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

static std::string toBase64(arnm_memory_block *data, int variant = sodium_base64_VARIANT_ORIGINAL) {
  if (!data || !data->size) { return ""; }
  size_t encodedSize = sodium_base64_encoded_len(data->size, variant);
  uint8_t *buffer = (uint8_t *)malloc(encodedSize);
  if (!buffer) { return ""; }
  if (nullptr == sodium_bin2base64((char *)buffer, encodedSize, data->data, data->size, variant)) {
    free(buffer);
    return "";
  }
  std::string base64String((const char *)buffer, encodedSize - 1);
  free(buffer);
  return base64String;
}

static std::string toHex(arnm_memory_block *data) {
  if (!data || !data->size) { return ""; }
  size_t hexSize = data->size * 2 + 1;
  uint8_t *buffer = (uint8_t *)malloc(hexSize);
  if (!buffer) { return ""; }
  sodium_bin2hex((char *)buffer, hexSize, data->data, data->size);
  std::string hex((char *)buffer, hexSize - 1);
  free(buffer);
  return hex;
}

static std::string toHex(uint8_t publicKey[32]) {
  uint8_t buffer[65];
  sodium_bin2hex((char *)buffer, 65, publicKey, 32);
  return std::string((char *)buffer, 64);
}

static arnm_memory_block fromHex(const char *hex) {
  arnm_memory_block result{};
  if (!hex) { return result; }
  size_t hex_size = strlen(hex);
  size_t binSize = hex_size / 2;
  if (binSize * 2 != hex_size) {
    printf("invalid hex size\n");
    return result;
  }
  result.size = binSize;
  result.data = (uint8_t *)malloc(binSize);
  size_t resultBinSize = 0;
  if (0 != sodium_hex2bin(result.data, binSize, hex, hex_size, nullptr, &resultBinSize, nullptr)) {
    printf("invalid hex: %s\n", hex);
  }
  return result;
}

TEST(PBToolsTest, TransactionBody_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(emptyTransactionBodyBase64, strlen(emptyTransactionBodyBase64));
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body_decode(&body, &bin, &mem);
  free(bin.data);
  arnm_release(&mem);
}

// An arena with nothing left is out of memory. Handing the zero sized remainder to the
// allocator instead would answer INVALID_PARAM, which sends the caller inspecting arguments
// that were all correct.
TEST(PBToolsTest, DecodeOnAnExhaustedArenaSaysOutOfMemory) {
  uint8_t garbage[64];
  for (size_t i = 0; i < sizeof(garbage); ++i) {
    garbage[i] = static_cast<uint8_t>(0xF0 | (i & 7));
  }
  arnm_memory_block bin{garbage, sizeof(garbage)};

  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 1024), ARNM_SUCCESS);
  uint8_t *hog = nullptr;
  ASSERT_EQ(arnm_alloc(&hog, 1024, &mem), ARNM_SUCCESS);
  ASSERT_EQ(arnm_arena_remaining(&mem), 0u)
      << "the arena has to be full for this test to mean anything";

  grdw_transaction_body body{};
  EXPECT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_ERROR_OUT_OF_MEMORY);
  grdw_gradido_transaction tx{};
  EXPECT_EQ(grdw_gradido_transaction_decode(&tx, &bin, &mem), ARNM_ERROR_OUT_OF_MEMORY);
  grdw_confirmed_transaction confirmed{};
  EXPECT_EQ(grdw_confirmed_transaction_decode(&confirmed, &bin, &mem), ARNM_ERROR_OUT_OF_MEMORY);

  arnm_release(&mem);
}

// A failing decode keeps its scratch buffer on purpose: these decoders run on a static arena
// that the caller resets, and what pbtools wrote before it gave up is what someone reads when a
// message will not decode. This test exists so the next reviewer — human or not — sees that the
// retained memory is a decision and not an oversight. See src/mapping/pb_workspace.h.
TEST(PBToolsTest, FailedDecodeKeepsItsWorkspaceForInspection) {
  uint8_t garbage[64];
  for (size_t i = 0; i < sizeof(garbage); ++i) {
    garbage[i] = static_cast<uint8_t>(0xF0 | (i & 7));
  }
  arnm_memory_block bin{garbage, sizeof(garbage)};

  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  const uint32_t empty_remaining = arnm_arena_remaining(&mem);
  ASSERT_GT(empty_remaining, 0u);

  grdw_transaction_body body{};
  EXPECT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_ERROR_DECODE_FAILED);
  EXPECT_LT(arnm_arena_remaining(&mem), empty_remaining)
      << "the workspace is kept on purpose, do not release it";

  // and the caller clears it, as the caller always does
  arnm_reset(&mem);
  EXPECT_EQ(arnm_arena_remaining(&mem), empty_remaining);
  arnm_release(&mem);
}

// reserve_memos took the address of a member before it knew the body existed, so a NULL body
// was a crash rather than an error. The init functions next to it had the same gap, while
// grdc_sign_key_pair_init and grdr_complete_transaction_init have always guarded.
TEST(PBToolsTest, WireEntryPointsSurviveANullPointer) {
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);

  EXPECT_EQ(grdw_transaction_body_reserve_memos(nullptr, 4, &mem), ARNM_ERROR_NULL_POINTER);
  // the null check comes first: an out of range count must not decide the outcome for a body
  // that was never there
  EXPECT_EQ(grdw_transaction_body_reserve_memos(nullptr, 999, &mem), ARNM_ERROR_NULL_POINTER);

  // and a valid body still reserves as before
  grdw_transaction_body body{};
  grdw_transaction_body_init(&body);
  EXPECT_EQ(grdw_transaction_body_reserve_memos(&body, 4, &mem), ARNM_SUCCESS);
  EXPECT_EQ(body.memos_count, 4u);
  EXPECT_EQ(grdw_transaction_body_reserve_memos(&body, 256, &mem), ARNM_ERROR_INVALID_PARAM);
  grdw_transaction_body_free(&body, &mem);

  // the init functions simply do nothing rather than writing through a null pointer
  grdw_transaction_body_init(nullptr);
  grdw_gradido_transaction_init(nullptr);
  grdw_confirmed_transaction_init(nullptr);

  arnm_release(&mem);
}

// A decode that fails says so with a decode error. All three wire decoders used to report
// ARNM_ERROR_ENCODE_FAILED for a malformed buffer, which sends a reader looking at the
// wrong half of the code. Nothing covered the failing path, so nothing objected.
TEST(PBToolsTest, DecodeOfGarbageReportsDecodeFailed) {
  uint8_t garbage[64];
  for (size_t i = 0; i < sizeof(garbage); ++i) {
    garbage[i] = static_cast<uint8_t>(0xF0 | (i & 7));
  }
  arnm_memory_block bin{garbage, sizeof(garbage)};

  {
    arnm mem{};
    grdw_transaction_body body{};
    ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
    EXPECT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_ERROR_DECODE_FAILED);
    arnm_release(&mem);
  }
  {
    arnm mem{};
    grdw_gradido_transaction tx{};
    ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
    EXPECT_EQ(grdw_gradido_transaction_decode(&tx, &bin, &mem), ARNM_ERROR_DECODE_FAILED);
    arnm_release(&mem);
  }
  {
    arnm mem{};
    grdw_confirmed_transaction confirmed{};
    ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
    EXPECT_EQ(grdw_confirmed_transaction_decode(&confirmed, &bin, &mem), ARNM_ERROR_DECODE_FAILED);
    arnm_release(&mem);
  }
}

TEST(PBtoolsTest, TransactionBody_Encode_OtherCommunity) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = createdAt1;

  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  arnm_alloc(&body.other_community_uuid, 16, &mem);
  memcpy(body.other_community_uuid, communityUuid.data, 16);
  free(communityUuid.data);

  body.transaction_type = GRDT_TRANSACTION_NONE;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  EXPECT_STREQ(base64.data(), transactionBodyOtherCommunityBase64);
  // printf("other community:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());

  arnm_release(&mem);
}

TEST(PBtoolsTest, TransactionBody_Decode_OtherCommunity) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin =
      fromBase64(transactionBodyOtherCommunityBase64, strlen(transactionBodyOtherCommunityBase64));
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_FALSE(body.memos);
  EXPECT_FALSE(body.memos_count);
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_NONE);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  ASSERT_TRUE(body.other_community_uuid);
  EXPECT_FALSE(memcmp(body.other_community_uuid, communityUuid.data, 16));
  free(communityUuid.data);

  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_CommunityRoot_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = createdAt1;

  grdw_community_root_assemble(
      &body.community_root, g_KeyPairs[0].public_key, g_KeyPairs[1].public_key,
      g_KeyPairs[2].public_key
  );

  body.transaction_type = GRDT_TRANSACTION_COMMUNITY_ROOT;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  EXPECT_STREQ(base64.data(), communityRootTransactionBodyBase64);
  // printf("community root:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());

  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_CommunityRoot_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin =
      fromBase64(communityRootTransactionBodyBase64, strlen(communityRootTransactionBodyBase64));
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt1.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt1.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_FALSE(body.memos);
  EXPECT_FALSE(body.memos_count);
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_COMMUNITY_ROOT);
  EXPECT_FALSE(memcmp(body.community_root.pubkey, g_KeyPairs[0].public_key, 32));
  EXPECT_FALSE(memcmp(body.community_root.gmw_pubkey, g_KeyPairs[1].public_key, 32));
  EXPECT_FALSE(memcmp(body.community_root.auf_pubkey, g_KeyPairs[2].public_key, 32));
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_RegisterAddress_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = createdAt1;

  uint8_t nameHash[32];
  crypto_generichash(nameHash, 32, g_KeyPairs[3].public_key, 32, NULL, 0);
  grdw_register_address_assemble(
      &body.register_address, g_KeyPairs[3].public_key, GRDT_ADDRESS_COMMUNITY_HUMAN, 1, nameHash,
      g_KeyPairs[4].public_key
  );

  body.transaction_type = GRDT_TRANSACTION_REGISTER_ADDRESS;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  EXPECT_EQ(base64, registerAddressTransactionBodyBase64);
  // printf("register address:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());

  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_RegisterAddress_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(
      registerAddressTransactionBodyBase64, strlen(registerAddressTransactionBodyBase64)
  );
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt1.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt1.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_FALSE(body.memos);
  EXPECT_FALSE(body.memos_count);
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_REGISTER_ADDRESS);
  EXPECT_FALSE(memcmp(body.register_address.user_pubkey, g_KeyPairs[3].public_key, 32));
  EXPECT_FALSE(memcmp(body.register_address.account_pubkey, g_KeyPairs[4].public_key, 32));
  EXPECT_EQ(body.register_address.address_type, GRDT_ADDRESS_COMMUNITY_HUMAN);
  EXPECT_EQ(body.register_address.derivation_index, 1);
  EXPECT_EQ(crypto_generichash_BYTES, 32);
  uint8_t nameHash[crypto_generichash_BYTES];
  crypto_generichash(nameHash, crypto_generichash_BYTES, g_KeyPairs[3].public_key, 32, NULL, 0);
  EXPECT_FALSE(memcmp(body.register_address.name_hash, nameHash, 32));
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Creation_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  grdw_transaction_body_reserve_memos(&body, 1, &mem);
  grdw_encrypted_memo memo = {.type = GRDT_MEMO_KEY_PLAIN};
  arnm_memory_block_alloc(&memo.memo, 13, &mem);
  assert(memo.memo.data);
  memcpy(memo.memo.data, "Hello World2", 13);
  grdw_transaction_body_set_memo(&body, &memo, 0);
  body.created_at = createdAt1;

  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  grdw_gradido_creation_assemble(
      &body.creation, g_KeyPairs[4].public_key, 10000000, communityUuid.data, targetDate.seconds
  );
  free(communityUuid.data);

  body.transaction_type = GRDT_TRANSACTION_CREATION;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  // printf("creation:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  EXPECT_EQ(base64, creationTransactionBodyBase64);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Creation_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(creationTransactionBodyBase64, strlen(creationTransactionBodyBase64));
  EXPECT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt1.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt1.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_TRUE(body.memos);
  EXPECT_EQ(body.memos_count, 1);
  EXPECT_EQ(body.memos[0].type, GRDT_MEMO_KEY_PLAIN);
  EXPECT_STREQ((const char *)body.memos[0].memo.data, "Hello World2");
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_CREATION);
  EXPECT_FALSE(memcmp(body.creation.recipient.pubkey, g_KeyPairs[4].public_key, 32));
  EXPECT_EQ(body.creation.recipient.amount, 10000000);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  EXPECT_FALSE(memcmp(body.creation.recipient.community_uuid, communityUuid.data, 16));
  free(communityUuid.data);
  EXPECT_EQ(body.creation.target_date.seconds, targetDate.seconds);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Transfer_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  grdw_transaction_body_reserve_memos(&body, 1, &mem);
  grdw_encrypted_memo memo = {.type = GRDT_MEMO_KEY_PLAIN};
  arnm_memory_block_alloc(&memo.memo, 13, &mem);
  assert(memo.memo.data);
  memcpy(memo.memo.data, "Hello World2", 13);
  grdw_transaction_body_set_memo(&body, &memo, 0);
  body.created_at = createdAt2;

  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  grdw_gradido_transfer_assemble(
      &body.transfer, g_KeyPairs[4].public_key, 100000, communityUuid.data, g_KeyPairs[5].public_key
  );
  free(communityUuid.data);

  body.transaction_type = GRDT_TRANSACTION_TRANSFER;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  // printf("transfer:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  EXPECT_EQ(base64, transferTransactionBodyBase64);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Transfer_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(transferTransactionBodyBase64, strlen(transferTransactionBodyBase64));
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt2.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt2.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_TRUE(body.memos);
  EXPECT_EQ(body.memos_count, 1);
  EXPECT_EQ(body.memos[0].type, GRDT_MEMO_KEY_PLAIN);
  EXPECT_STREQ((const char *)body.memos[0].memo.data, "Hello World2");
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_TRANSFER);
  EXPECT_FALSE(memcmp(body.transfer.sender.pubkey, g_KeyPairs[4].public_key, 32));
  EXPECT_EQ(body.transfer.sender.amount, 100000);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  EXPECT_FALSE(memcmp(body.transfer.sender.community_uuid, communityUuid.data, 16));
  free(communityUuid.data);
  EXPECT_FALSE(memcmp(body.transfer.recipient, g_KeyPairs[5].public_key, 32));
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Deferred_Transfer_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  grdw_transaction_body_reserve_memos(&body, 1, &mem);
  grdw_encrypted_memo memo = {.type = GRDT_MEMO_KEY_PLAIN};
  arnm_memory_block_alloc(&memo.memo, 13, &mem);
  assert(memo.memo.data);
  memcpy(memo.memo.data, "Hello World2", 13);
  grdw_transaction_body_set_memo(&body, &memo, 0);
  body.created_at = createdAt2;

  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  grdw_gradido_deferred_transfer_assemble(
      &body.deferred_transfer, g_KeyPairs[4].public_key, 100000, communityUuid.data,
      g_KeyPairs[5].public_key, 17261
  );
  free(communityUuid.data);

  body.transaction_type = GRDT_TRANSACTION_DEFERRED_TRANSFER;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  // printf("deferred transfer:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  EXPECT_EQ(base64, deferredTransferTransactionBodyBase64);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Deferred_Transfer_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(
      deferredTransferTransactionBodyBase64, strlen(deferredTransferTransactionBodyBase64)
  );
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt2.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt2.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_TRUE(body.memos);
  EXPECT_EQ(body.memos_count, 1);
  EXPECT_EQ(body.memos[0].type, GRDT_MEMO_KEY_PLAIN);
  EXPECT_STREQ((const char *)body.memos[0].memo.data, "Hello World2");
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_DEFERRED_TRANSFER);
  EXPECT_FALSE(memcmp(body.deferred_transfer.transfer.sender.pubkey, g_KeyPairs[4].public_key, 32));
  EXPECT_EQ(body.deferred_transfer.transfer.sender.amount, 100000);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  EXPECT_FALSE(
      memcmp(body.deferred_transfer.transfer.sender.community_uuid, communityUuid.data, 16)
  );
  free(communityUuid.data);
  EXPECT_FALSE(memcmp(body.deferred_transfer.transfer.recipient, g_KeyPairs[5].public_key, 32));
  EXPECT_EQ(body.deferred_transfer.timeout_duration, 17261);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Redeem_Deferred_Transfer_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  grdw_transaction_body_reserve_memos(&body, 1, &mem);
  grdw_encrypted_memo memo = {.type = GRDT_MEMO_KEY_PLAIN};
  arnm_memory_block_alloc(&memo.memo, 13, &mem);
  assert(memo.memo.data);
  memcpy(memo.memo.data, "Hello World2", 13);
  grdw_transaction_body_set_memo(&body, &memo, 0);
  body.created_at = createdAt2;

  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  grdw_gradido_redeem_deferred_transfer_assemble(
      &body.redeem_deferred_transfer, 15, g_KeyPairs[4].public_key, 100000, communityUuid.data,
      g_KeyPairs[5].public_key
  );
  free(communityUuid.data);

  body.transaction_type = GRDT_TRANSACTION_REDEEM_DEFERRED_TRANSFER;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  // printf("redeem deferred transfer:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  EXPECT_EQ(base64, redeemDeferredTransferTransactionBodyBase64);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Redeem_Deferred_Transfer_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(
      redeemDeferredTransferTransactionBodyBase64,
      strlen(redeemDeferredTransferTransactionBodyBase64)
  );
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt2.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt2.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_TRUE(body.memos);
  EXPECT_EQ(body.memos_count, 1);
  EXPECT_EQ(body.memos[0].type, GRDT_MEMO_KEY_PLAIN);
  EXPECT_STREQ((const char *)body.memos[0].memo.data, "Hello World2");
  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_REDEEM_DEFERRED_TRANSFER);
  EXPECT_FALSE(
      memcmp(body.redeem_deferred_transfer.transfer.sender.pubkey, g_KeyPairs[4].public_key, 32)
  );
  EXPECT_EQ(body.redeem_deferred_transfer.transfer.sender.amount, 100000);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  EXPECT_FALSE(
      memcmp(body.redeem_deferred_transfer.transfer.sender.community_uuid, communityUuid.data, 16)
  );
  free(communityUuid.data);
  EXPECT_FALSE(
      memcmp(body.redeem_deferred_transfer.transfer.recipient, g_KeyPairs[5].public_key, 32)
  );
  EXPECT_EQ(body.redeem_deferred_transfer.deferred_transfer_transaction_nr, 15);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Timeout_Deferred_Transfer_Encode) {
  init_key_pairs();
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = createdAt2;

  grdw_gradido_timeout_deferred_transfer_assemble(&body.timeout_deferred_transfer, 16);

  body.transaction_type = GRDT_TRANSACTION_TIMEOUT_DEFERRED_TRANSFER;
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_transaction_body_encode(&bufferPtr, &finalSize, &body, &mem), ARNM_SUCCESS);
  // printf("finalSize: %lld\n", finalSize);
  bufferPtr.size = finalSize;
  auto hex = toHex(&bufferPtr);
  auto base64 = toBase64(&bufferPtr);
  // printf("timeout deferred transfer:\n%s\n", base64.c_str());
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  EXPECT_EQ(base64, timeoutDeferredTransferTransactionBodyBase64);
  arnm_release(&mem);
}

TEST(PBToolsTest, TransactionBody_Timeout_Deferred_Transfer_Decode) {
  arnm mem{};
  grdw_transaction_body body{};
  auto bin = fromBase64(
      timeoutDeferredTransferTransactionBodyBase64,
      strlen(timeoutDeferredTransferTransactionBodyBase64)
  );
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS);
  free(bin.data);
  EXPECT_EQ(body.created_at.seconds, createdAt2.seconds);
  EXPECT_EQ(body.created_at.nanos, createdAt2.nanos);
  EXPECT_EQ(body.type, GRDT_CROSS_GROUP_LOCAL);
  EXPECT_FALSE(body.memos);
  EXPECT_FALSE(body.memos_count);

  EXPECT_EQ(body.transaction_type, GRDT_TRANSACTION_TIMEOUT_DEFERRED_TRANSFER);
  EXPECT_EQ(body.timeout_deferred_transfer.deferred_transfer_transaction_nr, 16);
  arnm_release(&mem);
}

// ###############    Gradido Transaction    ############################################

TEST(PBToolsTest, GradidoTransaction_Encode_CommunityRoot) {
  arnm mem{};
  grdw_gradido_transaction tx{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_gradido_transaction_init(&tx);
  tx.body_bytes =
      fromBase64(communityRootTransactionBodyBase64, strlen(communityRootTransactionBodyBase64));
  grdw_gradido_transaction_reserve_sig_map(&tx, 1, &mem);
  grdw_signature_pair signature{};
  memcpy(signature.public_key, g_KeyPairs[0].public_key, 32);
  unsigned long long sig_len = 64;
  crypto_sign_detached(
      signature.signature, &sig_len, (const unsigned char *)communityRootTransactionBodyBase64,
      strlen(communityRootTransactionBodyBase64), g_KeyPairs[0].private_key
  );
  const grdw_signature_pair_view signatureView = {signature.public_key, signature.signature};
  ASSERT_EQ(grdw_gradido_transaction_set_sig_pair(&tx, &signatureView, 0), ARNM_SUCCESS);
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_gradido_transaction_encode(&bufferPtr, &finalSize, &tx, &mem), ARNM_SUCCESS);
  bufferPtr.size = finalSize;
  auto base64 = toBase64(&bufferPtr);
  ASSERT_EQ(base64, communityRootTransactionBase64);
  // printf("signed community root tx: %s\n", base64.c_str());
  auto hex = toHex(&bufferPtr);
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  free(tx.body_bytes.data);
  tx.body_bytes.data = nullptr;
  grdw_gradido_transaction_free(&tx, &mem);
  arnm_release(&mem);
}

TEST(PBToolsTest, GradidoTransaction_Decode_CommunityRoot_1000X) {
  arnm_mono_timer timeUsed;
  arnm mem{};
  grdw_gradido_transaction tx{};
  grdw_gradido_transaction_init(&tx);

  grdw_transaction_body body{};
  grdw_transaction_body_init(&body);

  arnm_mono_timer_reset(&timeUsed);
  auto bin = fromBase64(communityRootTransactionBase64, strlen(communityRootTransactionBase64));
  alignas(8) uint8_t staticBuffer[BUFFER_SIZE * 2];
  ASSERT_EQ(arnm_init_arena_borrow(&mem, staticBuffer, BUFFER_SIZE * 2), ARNM_SUCCESS);
  char buffer[256];
  arnm_mono_timer_reset(&timeUsed);
  int i = 0;
  for (; i < 1000; ++i) {
    arnm_reset(&mem);

    ASSERT_EQ(grdw_gradido_transaction_decode(&tx, &bin, &mem), ARNM_SUCCESS);
    ASSERT_EQ(grdw_transaction_body_decode(&body, &tx.body_bytes, &mem), ARNM_SUCCESS);

    grdw_transaction_body_free(&body, &mem);
    grdw_gradido_transaction_free(&tx, &mem);
  }
  free(bin.data);

  arnm_mono_timer_string(buffer, 256, timeUsed);
  // printf("time for decode community root %d times: %s\n", i, buffer);
  std::cout << TIME_GTEST_BLUE << "time for decode community root " << i << " times: " << buffer
            << ANSI_TXT_DFT << std::endl;
  arnm_release(&mem);
}

TEST(PBToolsTest, GradidoTransaction_Encode_CommunityRoot_1000X) {
  arnm_mono_timer timeUsed;
  arnm mem{};

  grdw_gradido_transaction tx{};
  alignas(8) uint8_t staticBuffer[128]{};
  ASSERT_EQ(arnm_init_arena_borrow(&mem, staticBuffer, 128), ARNM_SUCCESS);
  grdw_gradido_transaction_init(&tx);
  // tx.body_bytes = fromBase64(communityRootTransactionBodyBase64,
  // strlen(communityRootTransactionBodyBase64));
  grdw_gradido_transaction_reserve_sig_map(&tx, 1, &mem);
  grdw_signature_pair signature{};
  memcpy(signature.public_key, g_KeyPairs[0].public_key, 32);
  unsigned long long sig_len = 64;
  crypto_sign_detached(
      signature.signature, &sig_len, (const unsigned char *)communityRootTransactionBodyBase64,
      strlen(communityRootTransactionBodyBase64), g_KeyPairs[0].private_key
  );
  const grdw_signature_pair_view signatureView = {signature.public_key, signature.signature};
  ASSERT_EQ(grdw_gradido_transaction_set_sig_pair(&tx, &signatureView, 0), ARNM_SUCCESS);

  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = createdAt1;
  memcpy(body.community_root.pubkey, g_KeyPairs[0].public_key, 32);
  memcpy(body.community_root.gmw_pubkey, g_KeyPairs[1].public_key, 32);
  memcpy(body.community_root.auf_pubkey, g_KeyPairs[2].public_key, 32);
  body.transaction_type = GRDT_TRANSACTION_COMMUNITY_ROOT;

  alignas(8) uint8_t staticBuffer2[304]{}; // multiple of 8, as the arena requires
  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  arnm mem2{};
  ASSERT_EQ(arnm_init_arena_borrow(&mem2, staticBuffer2, 304), ARNM_SUCCESS);
  int i = 0;
  arnm_mono_timer_reset(&timeUsed);
  for (; i < 1000; ++i) {
    arnm_reset(&mem2);
    arnm_memory_block_alloc(&tx.body_bytes, 128, &mem2);
    ASSERT_EQ(grdw_transaction_body_encode(&tx.body_bytes, &finalSize, &body, &mem2), ARNM_SUCCESS);
    arnm_memory_block_realloc(&tx.body_bytes, finalSize, &mem2);
    ASSERT_EQ(grdw_gradido_transaction_encode(&bufferPtr, &finalSize, &tx, &mem2), ARNM_SUCCESS);
    arnm_memory_block_free(&tx.body_bytes, &mem2);
  }
  char timerBuffer[256];
  arnm_mono_timer_string(timerBuffer, 256, timeUsed);
  std::cout << TIME_GTEST_BLUE << "time for encode community root " << i
            << " times: " << timerBuffer << ANSI_TXT_DFT << std::endl;
  // printf("time for encode community root %d times: %s\n", i, timerBuffer);
  grdw_gradido_transaction_free(&tx, &mem);
}

TEST(PBToolsTest, GradidoTransaction_Encode_TimeoutDeferredTransfer) {
  arnm mem{};
  grdw_gradido_transaction tx{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_gradido_transaction_init(&tx);
  tx.body_bytes = fromBase64(
      timeoutDeferredTransferTransactionBodyBase64,
      strlen(timeoutDeferredTransferTransactionBodyBase64)
  );
  tx.pairing_ledger_anchor.id = 17;
  tx.pairing_ledger_anchor.type = GRDT_LEDGER_ANCHOR_LEGACY_GRADIDO_DB_TRANSACTION_ID;

  uint8_t buffer[256]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 256};
  int finalSize = 0;
  ASSERT_EQ(grdw_gradido_transaction_encode(&bufferPtr, &finalSize, &tx, &mem), ARNM_SUCCESS);
  bufferPtr.size = finalSize;
  auto base64 = toBase64(&bufferPtr);
  EXPECT_EQ(base64, timeoutDeferredTransferTransactionBase64);
  // printf("not signed gradido transacion (timeout deferred transfer): %s\n", base64.c_str());
  auto hex = toHex(&bufferPtr);
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  free(tx.body_bytes.data);
  tx.body_bytes.data = nullptr;
  grdw_gradido_transaction_free(&tx, &mem);
  arnm_release(&mem);
}

TEST(PBToolsTest, GradidoTransaction_Decode_TimeoutDeferredTransfer) {
  arnm mem{};
  grdw_gradido_transaction tx{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE), ARNM_SUCCESS);
  grdw_gradido_transaction_init(&tx);
  auto serializedTx = fromBase64(
      timeoutDeferredTransferTransactionBase64, strlen(timeoutDeferredTransferTransactionBase64)
  );
  ASSERT_EQ(grdw_gradido_transaction_decode(&tx, &serializedTx, &mem), ARNM_SUCCESS);
  free(serializedTx.data);
  EXPECT_FALSE(tx.sig_map_count);
  EXPECT_FALSE(tx.sig_map);
  EXPECT_EQ(tx.pairing_ledger_anchor.id, 17);
  EXPECT_EQ(tx.pairing_ledger_anchor.type, GRDT_LEDGER_ANCHOR_LEGACY_GRADIDO_DB_TRANSACTION_ID);

  grdw_gradido_transaction_free(&tx, &mem);
  arnm_release(&mem);
}

// ###############  Confirmed Transaction    ############################################
TEST(PBToolsTest, ConfirmedTransaction_Encode_CommunityRoot) {
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE * 2), ARNM_SUCCESS);

  grdw_confirmed_transaction tx;
  grdw_confirmed_transaction_init(&tx);
  tx.id = 121;
  tx.transaction.body_bytes =
      fromBase64(communityRootTransactionBodyBase64, strlen(communityRootTransactionBodyBase64));
  ASSERT_EQ(grdw_gradido_transaction_reserve_sig_map(&tx.transaction, 1, &mem), ARNM_SUCCESS);
  grdw_signature_pair signature{};
  memcpy(signature.public_key, g_KeyPairs[0].public_key, 32);
  unsigned long long sig_len = 64;
  crypto_sign_detached(
      signature.signature, &sig_len, (const unsigned char *)communityRootTransactionBodyBase64,
      strlen(communityRootTransactionBodyBase64), g_KeyPairs[0].private_key
  );
  const grdw_signature_pair_view signatureView = {signature.public_key, signature.signature};
  ASSERT_EQ(
      grdw_gradido_transaction_set_sig_pair(&tx.transaction, &signatureView, 0), ARNM_SUCCESS
  );
  uint8_t buffer[512]{};
  arnm_memory_block bufferPtr = {.data = buffer, .size = 512};
  int finalSize = 0;
  tx.confirmed_at = confirmedAt;
  crypto_generichash_state state;
  crypto_generichash_init(&state, nullptr, 0, crypto_generichash_BYTES);
  crypto_generichash_update(&state, tx.transaction.body_bytes.data, tx.transaction.body_bytes.size);
  crypto_generichash_final(&state, tx.running_hash, 32);
  grdw_ledger_anchor_assemble_hiero_transaction_id(
      &tx.ledger_anchor, createdAt2.seconds, createdAt2.nanos, 0, 0, 121
  );
  ASSERT_EQ(grdw_confirmed_transaction_reserve_account_balances(&tx, 1, &mem), ARNM_SUCCESS);
  grdw_account_balance accountBalance;
  accountBalance.balance = 10000;
  memcpy(accountBalance.pubkey, g_KeyPairs[4].public_key, 32);
  arnm_memory_block communityUuid = fromHex(communityUuidHex);
  memcpy(accountBalance.community_uuid, communityUuid.data, 16);
  free(communityUuid.data);
  ASSERT_EQ(grdw_confirmed_transaction_copy_account_balance(&tx, &accountBalance, 0), ARNM_SUCCESS);

  ASSERT_EQ(grdw_confirmed_transaction_encode(&bufferPtr, &finalSize, &tx, &mem), ARNM_SUCCESS);
  bufferPtr.size = finalSize;
  auto base64 = toBase64(&bufferPtr);
  ASSERT_EQ(base64, confirmedCommunityRootTransactionBase64);
  // printf("complete confirmed community root tx: %s\n", base64.c_str());
  auto hex = toHex(&bufferPtr);
  // printf("xxd -r -ps <<< \"%s\" | protoscope\n", hex.c_str());
  free(tx.transaction.body_bytes.data);
  tx.transaction.body_bytes.data = nullptr;
  grdw_confirmed_transaction_free(&tx, &mem);
  arnm_release(&mem);
}

TEST(PBToolsTest, ConfirmedTransaction_Decode_CommunityRoot) {
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, BUFFER_SIZE * 2), ARNM_SUCCESS);

  grdw_confirmed_transaction tx;
  grdw_confirmed_transaction_init(&tx);
  auto base64 = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  ASSERT_EQ(grdw_confirmed_transaction_decode(&tx, &base64, &mem), ARNM_SUCCESS);
  EXPECT_EQ(tx.id, 121);
  auto bodyBytesBase64 = toBase64(&tx.transaction.body_bytes);
  EXPECT_EQ(bodyBytesBase64, communityRootTransactionBodyBase64);
  EXPECT_EQ(tx.confirmed_at.seconds, confirmedAt.seconds);
  EXPECT_EQ(tx.confirmed_at.nanos, confirmedAt.nanos);
  EXPECT_EQ(tx.account_balances_count, 1);
  EXPECT_EQ(tx.account_balances[0].balance, 10000);
  EXPECT_EQ(tx.ledger_anchor.type, GRDT_LEDGER_ANCHOR_HIERO_TRANSACTION_ID);
  EXPECT_EQ(
      tx.ledger_anchor.hiero_transaction_id.transactionValidStart.seconds, createdAt2.seconds
  );
  EXPECT_EQ(tx.ledger_anchor.hiero_transaction_id.transactionValidStart.nanos, createdAt2.nanos);
  EXPECT_EQ(tx.ledger_anchor.hiero_transaction_id.accountID.accountNum, 121);

  // everything the decode produced sits in the arena; only the base64 bytes came from malloc
  grdw_confirmed_transaction_free(&tx, &mem);
  free(base64.data);
  arnm_release(&mem);
}

// A decoded wire struct points at bytes, it does not own them, and the bytes it points at are
// the ones pbtools copied into the decoding arena -- never the source. The source can be an
// mmap of a block file that goes away right after the decode; the arena stays until the caller
// resets it. So: scribble over the source, and every view must still read the same.
TEST(PBToolsTest, DecodedViewsPointIntoTheArenaNotIntoTheSource) {
  alignas(8) static uint8_t arena_bytes[16u * 1024u];
  arnm mem{};
  ASSERT_EQ(arnm_init_arena_borrow(&mem, arena_bytes, sizeof(arena_bytes)), ARNM_SUCCESS);
  const auto in_arena = [](const void *p) {
    return p >= static_cast<const void *>(arena_bytes) &&
           p < static_cast<const void *>(arena_bytes + sizeof(arena_bytes));
  };

  auto confirmed_bin = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  grdw_confirmed_transaction confirmed;
  grdw_confirmed_transaction_init(&confirmed);
  ASSERT_EQ(grdw_confirmed_transaction_decode(&confirmed, &confirmed_bin, &mem), ARNM_SUCCESS);
  const grdw_gradido_transaction &tx = confirmed.transaction;
  ASSERT_EQ(tx.sig_map_count, 1);
  const std::vector<uint8_t> body_bytes(
      tx.body_bytes.data, tx.body_bytes.data + tx.body_bytes.size
  );
  const std::vector<uint8_t> public_key(
      tx.sig_map[0].public_key, tx.sig_map[0].public_key + SIGN_PUBLIC_KEY_SIZE
  );
  const std::vector<uint8_t> signature(
      tx.sig_map[0].signature, tx.sig_map[0].signature + SIGN_SIGNATURE_SIZE
  );

  auto body_bin = fromBase64(creationTransactionBodyBase64, strlen(creationTransactionBodyBase64));
  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  ASSERT_EQ(grdw_transaction_body_decode(&body, &body_bin, &mem), ARNM_SUCCESS);
  ASSERT_EQ(body.memos_count, 1);

  memset(confirmed_bin.data, 0xAA, confirmed_bin.size);
  memset(body_bin.data, 0xAA, body_bin.size);

  EXPECT_TRUE(in_arena(tx.body_bytes.data));
  EXPECT_TRUE(in_arena(tx.sig_map[0].public_key));
  EXPECT_TRUE(in_arena(tx.sig_map[0].signature));
  EXPECT_TRUE(in_arena(body.memos[0].memo.data));
  EXPECT_EQ(0, memcmp(tx.body_bytes.data, body_bytes.data(), body_bytes.size()));
  EXPECT_EQ(0, memcmp(tx.sig_map[0].public_key, public_key.data(), public_key.size()));
  EXPECT_EQ(0, memcmp(tx.sig_map[0].signature, signature.data(), signature.size()));
  EXPECT_STREQ(reinterpret_cast<const char *>(body.memos[0].memo.data), "Hello World2");

  free(confirmed_bin.data);
  free(body_bin.data);
  arnm_release(&mem);
}

// A decode starts with a workspace of the message size plus GRDM_PB_DECODE_SLACK. Every account
// balance costs pbtools about 40 bytes more than it takes on the wire, so forty of them outgrow
// that guess. The message is still valid and still has to decode: the workspace grows to the
// rest of the arena and the decode runs a second time.
// above the decode slack of 512 and below the ~1.6 KiB that forty balances add on top of it
constexpr uint32_t GRDW_TIGHT_EXTRA = 1024u;

TEST(PBToolsTest, ConfirmedTransaction_DecodeOutgrowsItsEstimatedWorkspace) {
  constexpr uint8_t kBalances = 40;
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 64u * 1024u), ARNM_SUCCESS);
  grdw_confirmed_transaction tx;
  grdw_confirmed_transaction_init(&tx);
  auto base64 = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  ASSERT_EQ(grdw_confirmed_transaction_decode(&tx, &base64, &mem), ARNM_SUCCESS);
  free(base64.data);

  const grdw_account_balance first = tx.account_balances[0];
  ASSERT_EQ(
      grdw_confirmed_transaction_reserve_account_balances(&tx, kBalances, &mem), ARNM_SUCCESS
  );
  for (uint8_t i = 0; i < kBalances; ++i) {
    grdw_account_balance balance = first;
    balance.balance = 1000 + i;
    ASSERT_EQ(grdw_confirmed_transaction_copy_account_balance(&tx, &balance, i), ARNM_SUCCESS);
  }
  static uint8_t encoded[8192];
  arnm_memory_block encoded_block{encoded, sizeof(encoded)};
  int encoded_size = 0;
  ASSERT_EQ(
      grdw_confirmed_transaction_encode(&encoded_block, &encoded_size, &tx, &mem), ARNM_SUCCESS
  );
  encoded_block.size = static_cast<uint32_t>(encoded_size);

  arnm fresh{};
  ASSERT_EQ(arnm_init_arena(&fresh, 64u * 1024u), ARNM_SUCCESS);
  grdw_confirmed_transaction decoded;
  grdw_confirmed_transaction_init(&decoded);
  ASSERT_EQ(grdw_confirmed_transaction_decode(&decoded, &encoded_block, &fresh), ARNM_SUCCESS);
  ASSERT_EQ(decoded.account_balances_count, kBalances);
  EXPECT_EQ(decoded.account_balances[kBalances - 1].balance, 1000 + kBalances - 1);
  EXPECT_EQ(decoded.id, tx.id);

  arnm_release(&fresh);

  // An arena larger than the guess and smaller than the need: the second run takes all of it,
  // still runs out, and that is the answer -- a third run would find nothing more.
  arnm tight{};
  const uint32_t tight_size = (encoded_block.size + GRDW_TIGHT_EXTRA + 7u) & ~7u;
  ASSERT_EQ(arnm_init_arena(&tight, tight_size), ARNM_SUCCESS);
  grdw_confirmed_transaction_init(&decoded);
  EXPECT_EQ(
      grdw_confirmed_transaction_decode(&decoded, &encoded_block, &tight), ARNM_ERROR_OUT_OF_MEMORY
  );
  arnm_release(&tight);
  arnm_release(&mem);
}

// ********** encoded_size against the real encoder **********
//
// encoded_size counts what pbtools would write without running it. It is only worth anything
// while it agrees with the encoder byte for byte, so every fixture goes through both, and so do
// the values that change a field's width: zeros pbtools leaves out, oneof members it writes
// anyway, and negative numbers that take ten bytes.

namespace {

uint32_t EncodedBody(const grdw_transaction_body &body, arnm *mem) {
  static uint8_t out[4096];
  arnm_memory_block dst{out, sizeof(out)};
  int written = 0;
  EXPECT_EQ(grdw_transaction_body_encode(&dst, &written, &body, mem), ARNM_SUCCESS);
  return static_cast<uint32_t>(written);
}

uint32_t EncodedConfirmed(const grdw_confirmed_transaction &tx, arnm *mem) {
  static uint8_t out[8192];
  arnm_memory_block dst{out, sizeof(out)};
  int written = 0;
  EXPECT_EQ(grdw_confirmed_transaction_encode(&dst, &written, &tx, mem), ARNM_SUCCESS);
  return static_cast<uint32_t>(written);
}

} // namespace

TEST(PBToolsTest, EncodedSizeMatchesTheEncoderForEveryBodyFixture) {
  for (const char *fixture :
       {transactionBodyOtherCommunityBase64, communityRootTransactionBodyBase64,
        registerAddressTransactionBodyBase64, creationTransactionBodyBase64,
        transferTransactionBodyBase64, deferredTransferTransactionBodyBase64,
        redeemDeferredTransferTransactionBodyBase64,
        timeoutDeferredTransferTransactionBodyBase64}) {
    arnm mem{};
    ASSERT_EQ(arnm_init_arena(&mem, 16u * 1024u), ARNM_SUCCESS);
    auto bin = fromBase64(fixture, strlen(fixture));
    grdw_transaction_body body;
    grdw_transaction_body_init(&body);
    ASSERT_EQ(grdw_transaction_body_decode(&body, &bin, &mem), ARNM_SUCCESS) << fixture;
    uint32_t size = 0;
    ASSERT_EQ(grdw_transaction_body_encoded_size(&body, &size), ARNM_SUCCESS) << fixture;
    EXPECT_EQ(size, EncodedBody(body, &mem)) << fixture;
    EXPECT_EQ(size, bin.size) << fixture;
    free(bin.data);
    arnm_release(&mem);
  }
}

TEST(PBToolsTest, EncodedSizeMatchesTheEncoderForTransactionFixtures) {
  for (const char *fixture :
       {communityRootTransactionBase64, timeoutDeferredTransferTransactionBase64}) {
    arnm mem{};
    ASSERT_EQ(arnm_init_arena(&mem, 16u * 1024u), ARNM_SUCCESS);
    auto bin = fromBase64(fixture, strlen(fixture));
    grdw_gradido_transaction tx;
    grdw_gradido_transaction_init(&tx);
    ASSERT_EQ(grdw_gradido_transaction_decode(&tx, &bin, &mem), ARNM_SUCCESS) << fixture;
    uint32_t size = 0;
    ASSERT_EQ(grdw_gradido_transaction_encoded_size(&tx, &size), ARNM_SUCCESS);
    EXPECT_EQ(size, bin.size) << fixture;
    free(bin.data);
    arnm_release(&mem);
  }
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 16u * 1024u), ARNM_SUCCESS);
  auto bin = fromBase64(
      confirmedCommunityRootTransactionBase64, strlen(confirmedCommunityRootTransactionBase64)
  );
  grdw_confirmed_transaction tx;
  grdw_confirmed_transaction_init(&tx);
  ASSERT_EQ(grdw_confirmed_transaction_decode(&tx, &bin, &mem), ARNM_SUCCESS);
  uint32_t size = 0;
  ASSERT_EQ(grdw_confirmed_transaction_encoded_size(&tx, &size), ARNM_SUCCESS);
  EXPECT_EQ(size, bin.size);
  EXPECT_EQ(size, EncodedConfirmed(tx, &mem));

  // pbtools refuses to fill a destination to its last byte: the exact size is one short, one
  // more is enough. Should pbtools ever lift that, the documentation of encoded_size is wrong.
  std::vector<uint8_t> room(size + 1u);
  arnm_memory_block exact{room.data(), size};
  int written = 0;
  EXPECT_EQ(
      grdw_confirmed_transaction_encode(&exact, &written, &tx, &mem),
      ARNM_ERROR_DESTINATION_BUFFER_TO_SMALL
  );
  arnm_memory_block one_more{room.data(), size + 1u};
  ASSERT_EQ(grdw_confirmed_transaction_encode(&one_more, &written, &tx, &mem), ARNM_SUCCESS);
  EXPECT_EQ(static_cast<uint32_t>(written), size);
  EXPECT_EQ(0, memcmp(room.data(), bin.data, size));
  free(bin.data);
  arnm_release(&mem);
}

TEST(PBToolsTest, EncodedSizeFollowsTheWidthOfEveryValue) {
  arnm mem{};
  ASSERT_EQ(arnm_init_arena(&mem, 64u * 1024u), ARNM_SUCCESS);
  uint8_t uuid[ARNM_UUID_BINARY_SIZE] = {1, 2, 3};
  uint8_t memo_bytes[300];
  memset(memo_bytes, 0x5A, sizeof(memo_bytes));

  grdw_transaction_body body;
  grdw_transaction_body_init(&body);
  body.created_at = {-1, -1}; // both sign extended to ten bytes
  body.type = GRDT_CROSS_GROUP_OUTBOUND;
  body.other_community_uuid = uuid;
  ASSERT_EQ(grdw_transaction_body_reserve_memos(&body, 2, &mem), ARNM_SUCCESS);
  const grdw_encrypted_memo shared = {GRDT_MEMO_KEY_SHARED_SECRET, {memo_bytes, 1}}; // type 0
  const grdw_encrypted_memo plain = {GRDT_MEMO_KEY_PLAIN, {memo_bytes, sizeof(memo_bytes)}};
  ASSERT_EQ(grdw_transaction_body_set_memo(&body, &shared, 0), ARNM_SUCCESS);
  ASSERT_EQ(grdw_transaction_body_set_memo(&body, &plain, 1), ARNM_SUCCESS);

  const auto expect_match = [&](const char *what) {
    uint32_t size = 0;
    ASSERT_EQ(grdw_transaction_body_encoded_size(&body, &size), ARNM_SUCCESS) << what;
    EXPECT_EQ(size, EncodedBody(body, &mem)) << what;
  };
  body.transaction_type = GRDT_TRANSACTION_NONE;
  expect_match("none");
  body.transaction_type = GRDT_TRANSACTION_TRANSFER;
  body.transfer.sender.amount = -1;
  expect_match("transfer, negative amount");
  body.transfer.sender.amount = 0;
  expect_match("transfer, amount 0 left out");
  body.transaction_type = GRDT_TRANSACTION_CREATION;
  body.creation.recipient.amount = INT64_MAX;
  body.creation.target_date.seconds = 0;
  expect_match("creation");
  body.transaction_type = GRDT_TRANSACTION_COMMUNITY_FRIENDS_UPDATE;
  body.community_friends_update.color_fusion = false;
  expect_match("friends update, empty sub-message");
  body.community_friends_update.color_fusion = true;
  expect_match("friends update");
  body.transaction_type = GRDT_TRANSACTION_REGISTER_ADDRESS;
  body.register_address.address_type = GRDT_ADDRESS_NONE;
  body.register_address.derivation_index = UINT32_MAX;
  expect_match("register address");
  body.transaction_type = GRDT_TRANSACTION_DEFERRED_TRANSFER;
  body.deferred_transfer.timeout_duration = 0;
  expect_match("deferred transfer, no timeout");
  body.transaction_type = GRDT_TRANSACTION_REDEEM_DEFERRED_TRANSFER;
  body.redeem_deferred_transfer.deferred_transfer_transaction_nr = UINT64_MAX;
  expect_match("redeem");
  body.transaction_type = GRDT_TRANSACTION_TIMEOUT_DEFERRED_TRANSFER;
  body.timeout_deferred_transfer.deferred_transfer_transaction_nr = 0;
  expect_match("timeout, empty sub-message");
  body.transaction_type = GRDT_TRANSACTION_COMMUNITY_ROOT;
  expect_match("community root");

  // Enums out of their range, above INT32_MAX: pbtools takes them as int and sign extends them
  // to ten bytes. Written through memcpy, a C++ cast to a value outside the enum is undefined.
  const uint32_t beyond_int32 = 0x80000000u;
  const auto set_raw = [&](auto &field) {
    static_assert(sizeof(field) == sizeof(beyond_int32), "the C enums are int-sized");
    memcpy(&field, &beyond_int32, sizeof(beyond_int32));
  };
  set_raw(body.memos[1].type);
  expect_match("memo type beyond int32");
  set_raw(body.type);
  expect_match("cross group type beyond int32");
  body.transaction_type = GRDT_TRANSACTION_REGISTER_ADDRESS;
  set_raw(body.register_address.address_type);
  expect_match("address type beyond int32");

  body.transaction_type = static_cast<grdt_transaction>(200);
  uint32_t untouched = 7;
  EXPECT_EQ(grdw_transaction_body_encoded_size(&body, &untouched), ARNM_ERROR_ENUM_UNKNOWN);
  EXPECT_EQ(untouched, 7u);

  // a confirmed transaction around it, with every shape of ledger anchor
  uint8_t body_bytes[200];
  memset(body_bytes, 0x11, sizeof(body_bytes));
  uint8_t key[SIGN_PUBLIC_KEY_SIZE] = {9};
  uint8_t signature[SIGN_SIGNATURE_SIZE] = {8};
  grdw_confirmed_transaction tx;
  grdw_confirmed_transaction_init(&tx);
  tx.id = 0;
  tx.confirmed_at = {INT64_MIN, 999999999};
  tx.transaction.body_bytes = {body_bytes, sizeof(body_bytes)};
  ASSERT_EQ(grdw_gradido_transaction_reserve_sig_map(&tx.transaction, 3, &mem), ARNM_SUCCESS);
  const grdw_signature_pair_view view = {key, signature};
  for (uint8_t i = 0; i < 3; ++i) {
    ASSERT_EQ(grdw_gradido_transaction_set_sig_pair(&tx.transaction, &view, i), ARNM_SUCCESS);
  }
  ASSERT_EQ(grdw_confirmed_transaction_reserve_account_balances(&tx, 3, &mem), ARNM_SUCCESS);
  const int64_t balances[] = {0, -5, INT64_MAX};
  for (uint8_t i = 0; i < 3; ++i) {
    grdw_account_balance balance{};
    balance.balance = balances[i];
    ASSERT_EQ(grdw_confirmed_transaction_copy_account_balance(&tx, &balance, i), ARNM_SUCCESS);
  }
  const auto expect_confirmed = [&](const char *what) {
    uint32_t size = 0;
    ASSERT_EQ(grdw_confirmed_transaction_encoded_size(&tx, &size), ARNM_SUCCESS) << what;
    EXPECT_EQ(size, EncodedConfirmed(tx, &mem)) << what;
  };
  tx.ledger_anchor.type = GRDT_LEDGER_ANCHOR_UNSPECIFIED;
  tx.ledger_anchor.id = 0;
  expect_confirmed("unspecified anchor, id 0 still written");
  tx.ledger_anchor.type = GRDT_LEDGER_ANCHOR_LEGACY_GRADIDO_DB_TRANSACTION_ID;
  tx.ledger_anchor.id = 300;
  expect_confirmed("legacy id anchor");
  memcpy(&tx.ledger_anchor.type, &beyond_int32, sizeof(beyond_int32));
  expect_confirmed("anchor type beyond int32");
  tx.ledger_anchor.type = GRDT_LEDGER_ANCHOR_HIERO_TRANSACTION_ID;
  tx.ledger_anchor.hiero_transaction_id = {};
  expect_confirmed("hiero anchor, account number 0 still written");
  tx.ledger_anchor.hiero_transaction_id.transactionValidStart = {1700000000, 5};
  tx.ledger_anchor.hiero_transaction_id.accountID = {-1, 2, 123456};
  expect_confirmed("hiero anchor");
  tx.transaction.pairing_ledger_anchor = tx.ledger_anchor;
  expect_confirmed("with pairing anchor");
  tx.id = UINT64_MAX;
  expect_confirmed("largest id");

  arnm_release(&mem);
}
