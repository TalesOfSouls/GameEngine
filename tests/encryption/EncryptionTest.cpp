#include "../TestFramework.h"
#include "../../encoding/Hex.h"
#include "../../utils/StringUtils.h"
#include "../../hash/Sha256.h"
#include "../../hash/Hkdf.h"
#include "../../encryption/ChaCha20Poly1305.h"
#include "../../encryption/X25519.h"
#include "../../encryption/Ed25519.h"

/**
 * Encryption tests
 *
 * ChaCha20, Poly1305 and the AEAD are verified against RFC 8439, X25519 against
 * RFC 7748, Ed25519 against RFC 8032 and HKDF against RFC 5869. The additional AEAD length cases (block
 * boundaries of ChaCha20 and Poly1305) were generated with a reference
 * implementation (python cryptography / OpenSSL).
 */

static int32 encryption_hex_decode(const char* hex, byte* out) {
    return hex_decode(hex, str_length(hex), out);
}

static const char ENCRYPTION_SUNSCREEN[] =
    "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";

static void test_encryption_chacha20() {
    // RFC 8439 2.4.2
    byte key[32];
    for (int32 i = 0; i < 32; ++i) {
        key[i] = (byte) i;
    }

    byte nonce[12];
    encryption_hex_decode("000000000000004a00000000", nonce);

    byte expected[sizeof(ENCRYPTION_SUNSCREEN)];
    const int32 length = encryption_hex_decode(
        "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0bf91b65c5524733ab8f593dabcd62b357"
        "1639d624e65152ab8f530c359f0861d807ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab7793736"
        "5af90bbf74a35be6b40b8eedf2785e42874d",
        expected
    );

    TEST_EQUALS(length, (int32) sizeof(ENCRYPTION_SUNSCREEN) - 1);

    byte cipher[sizeof(ENCRYPTION_SUNSCREEN)];
    chacha20_xor(key, 1, nonce, (const byte *) ENCRYPTION_SUNSCREEN, cipher, length);
    TEST_MEMORY_EQUALS(cipher, expected, length);

    // Decryption is the same operation (in place)
    chacha20_xor(key, 1, nonce, cipher, cipher, length);
    TEST_MEMORY_EQUALS(cipher, ENCRYPTION_SUNSCREEN, length);
}

// The SIMD version (/arch:AVX2, -mavx2) must have the same result as the scalar version for all lengths
static void test_encryption_chacha20_simd() {
    byte key[32];
    byte nonce[12];
    for (int32 i = 0; i < 32; ++i) {
        key[i] = (byte) (i * 11 + 3);
        nonce[i % 12] = (byte) (i * 5 + 1);
    }

    byte plain[1400];
    for (int32 i = 0; i < (int32) sizeof(plain); ++i) {
        plain[i] = (byte) (i * 7);
    }

    int32 wrong = 0;
    for (int32 length = 0; length < (int32) sizeof(plain); ++length) {
        // One byte more than required: nothing is written behind the output
        byte scalar[sizeof(plain) + 1];
        byte simd[sizeof(plain) + 1];
        memcpy(simd, plain, length);
        scalar[length] = simd[length] = 0xAA;

        // The block counter overflows
        chacha20_xor(key, 0xFFFFFFFAU, nonce, plain, scalar, length, 1);
        chacha20_xor(key, 0xFFFFFFFAU, nonce, simd, simd, length, 8);

        wrong += memcmp(scalar, simd, length + 1) != 0;
    }

    TEST_EQUALS(wrong, 0);
}

static void test_encryption_poly1305() {
    // RFC 8439 2.5.2
    byte key[32];
    encryption_hex_decode("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b", key);

    byte expected[16];
    encryption_hex_decode("a8061dc1305136c6c22b8baf0c0127a9", expected);

    const char message[] = "Cryptographic Forum Research Group";

    byte tag[16];
    poly1305(key, (const byte *) message, sizeof(message) - 1, tag);
    TEST_MEMORY_EQUALS(tag, expected, 16);

    // Streaming with odd chunk sizes gives the same tag
    Poly1305Context ctx;
    poly1305_init(&ctx, key);
    poly1305_update(&ctx, (const byte *) message, 3);
    poly1305_update(&ctx, (const byte *) message + 3, 17);
    poly1305_update(&ctx, (const byte *) message + 20, sizeof(message) - 1 - 20);
    poly1305_final(&ctx, tag);
    TEST_MEMORY_EQUALS(tag, expected, 16);
}

static void test_encryption_aead_rfc() {
    // RFC 8439 2.8.2
    byte key[32];
    for (int32 i = 0; i < 32; ++i) {
        key[i] = (byte) (0x80 + i);
    }

    byte nonce[12];
    encryption_hex_decode("070000004041424344454647", nonce);

    byte aad[12];
    encryption_hex_decode("50515253c0c1c2c3c4c5c6c7", aad);

    byte expected_cipher[sizeof(ENCRYPTION_SUNSCREEN)];
    const int32 length = encryption_hex_decode(
        "d31a8d34648e60db7b86afbc53ef7ec2a4aded51296e08fea9e2b5a736ee62d63dbea45e8ca9671282fafb69da92728b"
        "1a71de0a9e060b2905d6a5b67ecd3b3692ddbd7f2d778b8c9803aee328091b58fab324e4fad675945585808b4831d7bc"
        "3ff4def08e4b7a9de576d26586cec64b6116",
        expected_cipher
    );

    byte expected_tag[16];
    encryption_hex_decode("1ae10b594f09e26a7e902ecbd0600691", expected_tag);

    byte cipher[sizeof(ENCRYPTION_SUNSCREEN)];
    byte tag[16];
    aead_chacha20_poly1305_seal(key, nonce, aad, sizeof(aad), (const byte *) ENCRYPTION_SUNSCREEN, length, cipher, tag);

    TEST_MEMORY_EQUALS(cipher, expected_cipher, length);
    TEST_MEMORY_EQUALS(tag, expected_tag, 16);

    byte plain[sizeof(ENCRYPTION_SUNSCREEN)];
    TEST_TRUE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
    TEST_MEMORY_EQUALS(plain, ENCRYPTION_SUNSCREEN, length);

    // Any modification is detected and the output is not written
    memset(plain, 0xAA, sizeof(plain));

    cipher[5] ^= 0x01;
    TEST_FALSE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
    TEST_EQUALS(plain[0], 0xAA);
    cipher[5] ^= 0x01;

    aad[0] ^= 0x01;
    TEST_FALSE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
    aad[0] ^= 0x01;

    tag[15] ^= 0x80;
    TEST_FALSE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
    tag[15] ^= 0x80;

    nonce[11] ^= 0x01;
    TEST_FALSE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
    nonce[11] ^= 0x01;

    TEST_TRUE(aead_chacha20_poly1305_open(key, nonce, aad, sizeof(aad), cipher, length, tag, plain));
}

// Test case of test_encryption_aead_lengths()
struct EncryptionAeadLengthCase {
    int32 length;
    int32 aad_length;
    const char* tag;
    const char* cipher_sha256;
};

static void test_encryption_aead_lengths() {
    const EncryptionAeadLengthCase cases[] = {
        {0, 0, "a0784d7a4716f3feb4f64e7f4b39bf04", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {1, 0, "aeb2d772ded361e89a5fd667aeadecd2", "35af2d15ebde4d67b29569ec19749e813c76f02286afc5a2a9871c2bfbdaab32"},
        {15, 3, "42da23a71f6cee5dbec129e5741418d5", "4239432e8a5ddae245f364ee3485b00eb130ac444e4eb38b0241d630cc8576b4"},
        {16, 16, "d590275731768f4da09b7dd7ceca2824", "c34d63c90d47b89d0c196c69132b622bec4767534a4a3c664b9a697fb5bc0e79"},
        {17, 1, "8a12daf6ea3ee419ef6937a1a52fb399", "35abda89265008d8eb3dc4bf0094736a4d70e566e771a6efd1a25fdba23efc47"},
        {63, 12, "2c9ebdb4cd9d7a9ad06f731125d965a1", "71d68d80796c08a4361bb62f14ce280f3b7dd30ef02c422bf0ffc44c63b7ff7c"},
        {64, 24, "6d5ce6317d3651c45594d51832879c1e", "fc9d41b8ab18827dbc73fb456c9aff932e6adcd26fe7784c8d568ac22b0e1735"},
        {65, 0, "bc8b16a1e7a2058117375d659bf2f32c", "a54dc012c4090324ad3df670e89c027c07059952213a7ae375ca3b88f849c4ed"},
        {255, 24, "477c45793b98c4b73366b80444a5c2dc", "83796d44f8b47517286f564626b34cba68882fedf9076dcb41d85d1f6c569534"},
        {1360, 24, "78fca9d0b21648f280deba5a4991aa81", "a6972e844f0550e08f0bc64280c1bdc0230dc9b8b84cbcb37f1d435298dc0229"},
    };

    byte key[32];
    for (int32 i = 0; i < 32; ++i) {
        key[i] = (byte) (0x80 + i);
    }

    byte nonce[12];
    encryption_hex_decode("070000004041424344454647", nonce);

    int32 wrong = 0;
    for (int32 c = 0; c < (int32) ARRAY_COUNT(cases); ++c) {
        byte plain[1360];
        byte aad[24];
        byte cipher[1360];
        byte tag[16];

        for (int32 i = 0; i < cases[c].length; ++i) {
            plain[i] = (byte) ((i * 7 + cases[c].length) & 255);
        }

        for (int32 i = 0; i < cases[c].aad_length; ++i) {
            aad[i] = (byte) ((i * 13 + 1) & 255);
        }

        aead_chacha20_poly1305_seal(key, nonce, aad, cases[c].aad_length, plain, cases[c].length, cipher, tag);

        byte expected_tag[16];
        encryption_hex_decode(cases[c].tag, expected_tag);
        wrong += memcmp(tag, expected_tag, 16) != 0;

        byte digest[32];
        byte expected_digest[32];
        sha256_hash(cipher, cases[c].length, digest);
        encryption_hex_decode(cases[c].cipher_sha256, expected_digest);
        wrong += memcmp(digest, expected_digest, 32) != 0;

        byte decrypted[1360];
        wrong += !aead_chacha20_poly1305_open(key, nonce, aad, cases[c].aad_length, cipher, cases[c].length, tag, decrypted);
        wrong += memcmp(decrypted, plain, cases[c].length) != 0;
    }

    TEST_EQUALS(wrong, 0);
}

static void test_encryption_x25519() {
    // RFC 7748 6.1
    byte alice_private[32];
    byte bob_private[32];
    byte expected_alice_public[32];
    byte expected_bob_public[32];
    byte expected_shared[32];

    encryption_hex_decode("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", alice_private);
    encryption_hex_decode("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", bob_private);
    encryption_hex_decode("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a", expected_alice_public);
    encryption_hex_decode("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", expected_bob_public);
    encryption_hex_decode("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", expected_shared);

    byte alice_public[32];
    byte bob_public[32];
    x25519_public_key(alice_public, alice_private);
    x25519_public_key(bob_public, bob_private);

    TEST_MEMORY_EQUALS(alice_public, expected_alice_public, 32);
    TEST_MEMORY_EQUALS(bob_public, expected_bob_public, 32);

    byte shared_alice[32];
    byte shared_bob[32];
    TEST_TRUE(x25519_shared(shared_alice, alice_private, bob_public));
    TEST_TRUE(x25519_shared(shared_bob, bob_private, alice_public));

    TEST_MEMORY_EQUALS(shared_alice, expected_shared, 32);
    TEST_MEMORY_EQUALS(shared_bob, expected_shared, 32);

    // Low order point (0) -> all zero result is rejected
    byte zero_point[32] = {};
    byte shared[32];
    TEST_FALSE(x25519_shared(shared, alice_private, zero_point));
}

static void test_encryption_x25519_iterated() {
    // RFC 7748 5.2: k = u = 9, after one iteration
    byte k[32] = {9};
    byte u[32] = {9};
    byte result[32];

    x25519(result, k, u);

    byte expected[32];
    encryption_hex_decode("422c8e7a6227d7bca1350b3e2bb7279f7897b87bb6854b783c60e80311ae3079", expected);
    TEST_MEMORY_EQUALS(result, expected, 32);

    // After 1000 iterations
    for (int32 i = 1; i < 1000; ++i) {
        memcpy(u, k, 32);
        memcpy(k, result, 32);
        x25519(result, k, u);
    }

    encryption_hex_decode("684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51", expected);
    TEST_MEMORY_EQUALS(result, expected, 32);
}

struct EncryptionEd25519Vector {
    const char* seed;
    const char* public_key;
    const char* message;
    const char* signature;
};

static void test_encryption_ed25519() {
    // RFC 8032 7.1 test 1-3, the 200 byte message was generated with the RFC 8032 reference code
    static const EncryptionEd25519Vector vectors[] = {
        {
            "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
            "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
            "",
            "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
        },
        {
            "4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
            "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c",
            "72",
            "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00",
        },
        {
            "c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
            "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025",
            "af82",
            "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a",
        },
        {
            "b256e90eb5d069156fa6a6d9120293633430e3b8a8c77a5344395e943034dc23",
            "e5cfd849907101ceddd43dd403ea3182f8904824d202de68e4e0cc7ceca5638a",
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9fa0a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7",
            "79c923eaa544ea1a9ebedde03dcae131a48613335f8e8cc949068f4b0871df2db1f0ccccc82fa1893e68878cace47528ef587379f3357f9c262e876bf2a98709",
        },
    };

    int32 wrong = 0;
    for (int32 v = 0; v < ARRAY_COUNT(vectors); ++v) {
        byte seed[ED25519_SEED_SIZE];
        byte expected_public[ED25519_PUBLIC_KEY_SIZE];
        byte expected_signature[ED25519_SIGNATURE_SIZE];
        byte message[256];

        encryption_hex_decode(vectors[v].seed, seed);
        encryption_hex_decode(vectors[v].public_key, expected_public);
        encryption_hex_decode(vectors[v].signature, expected_signature);
        const int32 length = encryption_hex_decode(vectors[v].message, message);

        byte public_key[ED25519_PUBLIC_KEY_SIZE];
        ed25519_public_key(public_key, seed);
        wrong += memcmp(public_key, expected_public, ED25519_PUBLIC_KEY_SIZE) != 0;

        byte signature[ED25519_SIGNATURE_SIZE];
        ed25519_sign(signature, message, (size_t) length, seed, public_key);
        wrong += memcmp(signature, expected_signature, ED25519_SIGNATURE_SIZE) != 0;

        wrong += !ed25519_verify(signature, message, (size_t) length, public_key);
    }

    TEST_EQUALS(wrong, 0);
}

static void test_encryption_ed25519_forgery() {
    byte seed[ED25519_SEED_SIZE];
    encryption_hex_decode("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb", seed);

    byte public_key[ED25519_PUBLIC_KEY_SIZE];
    ed25519_public_key(public_key, seed);

    byte message[40];
    for (int32 i = 0; i < 40; ++i) {
        message[i] = (byte) i;
    }

    byte signature[ED25519_SIGNATURE_SIZE];
    ed25519_sign(signature, message, sizeof(message), seed, public_key);
    TEST_TRUE(ed25519_verify(signature, message, sizeof(message), public_key));

    // Every changed bit of the message, R or S breaks the signature
    message[17] ^= 0x01;
    TEST_FALSE(ed25519_verify(signature, message, sizeof(message), public_key));
    message[17] ^= 0x01;

    signature[3] ^= 0x80;
    TEST_FALSE(ed25519_verify(signature, message, sizeof(message), public_key));
    signature[3] ^= 0x80;

    signature[40] ^= 0x02;
    TEST_FALSE(ed25519_verify(signature, message, sizeof(message), public_key));
    signature[40] ^= 0x02;

    // Another key
    byte other_seed[ED25519_SEED_SIZE] = {1};
    byte other_public[ED25519_PUBLIC_KEY_SIZE];
    ed25519_public_key(other_public, other_seed);
    TEST_FALSE(ed25519_verify(signature, message, sizeof(message), other_public));

    // S + L is the same point but not canonical (signature malleability)
    byte malleable[ED25519_SIGNATURE_SIZE];
    memcpy(malleable, signature, sizeof(malleable));

    int32 carry = 0;
    for (int32 i = 0; i < 32; ++i) {
        const int32 sum = malleable[32 + i] + (int32) ED25519_L[i] + carry;
        malleable[32 + i] = (byte) sum;
        carry = sum >> 8;
    }

    TEST_FALSE(ed25519_verify(malleable, message, sizeof(message), public_key));

    // A public key that isn't a point on the curve (y = 2 has no x)
    byte invalid_public[ED25519_PUBLIC_KEY_SIZE] = {2};
    TEST_FALSE(ed25519_verify(signature, message, sizeof(message), invalid_public));

    TEST_TRUE(ed25519_verify(signature, message, sizeof(message), public_key));
}

static void test_encryption_hkdf() {
    // RFC 5869 A.1
    byte ikm[22];
    memset(ikm, 0x0b, sizeof(ikm));

    byte salt[13];
    for (int32 i = 0; i < 13; ++i) {
        salt[i] = (byte) i;
    }

    byte info[10];
    for (int32 i = 0; i < 10; ++i) {
        info[i] = (byte) (0xf0 + i);
    }

    byte expected[42];
    encryption_hex_decode("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865", expected);

    byte okm[42];
    TEST_TRUE(hkdf_sha256(salt, sizeof(salt), ikm, sizeof(ikm), info, sizeof(info), okm, sizeof(okm)));
    TEST_MEMORY_EQUALS(okm, expected, sizeof(okm));

    // Too much output is rejected
    byte large[8];
    byte prk[32] = {};
    TEST_FALSE(hkdf_sha256_expand(prk, NULL, 0, large, 255 * 32 + 1));
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main EncryptionEncryptionTest
#endif

int main() {
    TEST_INIT(128);

    TEST_RUN(test_encryption_chacha20);
    TEST_RUN(test_encryption_chacha20_simd);
    TEST_RUN(test_encryption_poly1305);
    TEST_RUN(test_encryption_aead_rfc);
    TEST_RUN(test_encryption_aead_lengths);
    TEST_RUN(test_encryption_x25519);
    TEST_RUN(test_encryption_x25519_iterated);
    TEST_RUN(test_encryption_ed25519);
    TEST_RUN(test_encryption_ed25519_forgery);
    TEST_RUN(test_encryption_hkdf);

    TEST_FINALIZE();

    return 0;
}
