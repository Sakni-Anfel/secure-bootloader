/*
 * uECC.c
 *
 *  Created on: Mar 5, 2026
 *      Author: HP
 */

#include "uECC.h"
#include "main.h"

/* ================= VERIFY SIGNATURE ================= */
uint8_t Boot_VerifySignature(uint32_t app_address, uint32_t app_size, const uint8_t *signature)
{
    /* --- Step 1: SHA-256 of flashed app in-place --- */
    uint8_t digest[32];
    size_t  digest_len = 0;

    cmox_sha256_handle_t sha_handle;
    cmox_hash_handle_t  *hash = cmox_sha256_construct(&sha_handle);

    if (hash == NULL)                                          return 0;
    if (cmox_hash_init(hash)           != CMOX_HASH_SUCCESS)  return 0;
    if (cmox_hash_setTagLen(hash, 32U) != CMOX_HASH_SUCCESS)  return 0;

    if (cmox_hash_append(hash, (const uint8_t *)app_address, (size_t)app_size)
        != CMOX_HASH_SUCCESS)
    {
        cmox_hash_cleanup(hash);
        return 0;
    }

    if (cmox_hash_generateTag(hash, digest, &digest_len) != CMOX_HASH_SUCCESS)
    {
        cmox_hash_cleanup(hash);
        return 0;
    }
    cmox_hash_cleanup(hash);

    /* --- Step 2: ECDSA P-256 verify --- */
    static uint8_t ecc_membuf[CMOX_ECC_MEMBUF_SIZE] __attribute__((aligned(8)));

    cmox_ecc_handle_t ecc_ctx;
    memset(&ecc_ctx, 0, sizeof(ecc_ctx));
    cmox_ecc_construct(&ecc_ctx, CMOX_MATH_FUNCS_FAST,
                       ecc_membuf, sizeof(ecc_membuf));

    uint32_t          fault_check = 0;
    cmox_ecc_retval_t rv;

    rv = cmox_ecdsa_verify(
        &ecc_ctx,
        CMOX_ECC_SECP256R1_LOWMEM,
        PUBLIC_KEY,   64U,
        digest,       32U,
        signature,    64U,
        &fault_check
    );

    cmox_ecc_cleanup(&ecc_ctx);

    if ((rv == CMOX_ECC_AUTH_SUCCESS) && (fault_check == CMOX_ECC_AUTH_SUCCESS))
        return 1;

    extern UART_HandleTypeDef huart2;
     uint8_t dbg[10] = {
         0xEE, 0xFF,
         (uint8_t)(rv >> 24), (uint8_t)(rv >> 16),
         (uint8_t)(rv >> 8),  (uint8_t)(rv),
         signature[0], signature[1], signature[2], signature[3]
     };
     HAL_UART_Transmit(&huart2, dbg, sizeof(dbg), 200U);
    return 0;
}
