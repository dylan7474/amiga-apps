/*
 * ed25519 / curve25519 implementation for Amiga
 *
 * Based on public domain code from the SUPERCOP-20221122 suite:
 *   - Daniel J. Bernstein
 *   - Niels Duif
 *   - Tanja Lange
 *   - Peter Schwabe (lead)
 *   - Bo-Yin Yang
 *   - Matthew Dempsky
 *
 * Rewritten and extended by:
 *   - Stefan "Bebbo" Franke <s.franke@bebbosoft.de>
 *
 * This file remains in the public domain.
 * Derived from SUPERCOP public domain sources, adapted to use 16-bit integers
 * and modified for Amiga-specific requirements.
 */

#define REPLACE_STDIO
#ifdef __AMIGA__
#include <amistdio.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stabs.h>
#else
#include "amiemul.h"
#endif
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

#include "test.h"
#include "rand.h"
#include "sha256.h"
#include "ed25519.h"
#include "ed25519i.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __AMIGA__
__attribute((section(".text")))
#endif
const uint8_t fe_basePoint[32] = { 9 };


#ifdef __AMIGA__
__attribute((section(".text")))
#endif
const ed25519 zero = {};

#ifdef __AMIGA__
__attribute((section(".text")))
#endif
const ge25519 ge25519_base = {
		{EDX(0xD51A, 0x8F25), EDX(0x2D60, 0xC956), EDX(0xA7B2, 0x9525), EDX(0xC760, 0x692C), EDX(0xDC5C, 0xFDD6), EDX(0xE231, 0xC0A4), EDX(0x53FE, 0xCD6E), EDX(0x36D3, 0x2169), },
		{EDX(0x6658, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), },
		{EDX(0x0001, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), },
		{EDX(0xDDA3, 0xA5B7), EDX(0x8AB3, 0x6DDE), EDX(0x52F5, 0x7751), EDX(0x9F80, 0x20F0), EDX(0xE37D, 0x64AB), EDX(0x4E8E, 0x66EA), EDX(0x7665, 0xD78B), EDX(0x5F0F, 0x6787), }
	};

/* 2*d */
#ifdef __AMIGA__
__attribute((section(".text")))
#endif
const ed25519 ge25519_ec2d = {EDX(0xF159, 0x26B2), EDX(0x9B94, 0xEBD6), EDX(0xB156, 0x8283), EDX(0x149A, 0x00E0), EDX(0xD130, 0xEEF3), EDX(0x80F2, 0x198E), EDX(0xFCE7, 0x56DF), EDX(0xD9DC, 0x2406), };

/*Arithmetic modulo the group order m = 2^252 +  27742317777372353535851937790883648493 = 7237005577332262213973186563042994240857116359379907606001950938285454250989 */
#ifdef __AMIGA__
__attribute((section(".text")))
#endif
static const uint16_t ed25519_m[16] = {
	0xD3ED, 0x5CF5, 0x631A, 0x5812, 0x9CD6, 0xA2F7, 0xF9DE, 0x14DE,
	0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1000,
};

#ifdef __AMIGA__
__attribute((section(".text")))
#endif
static const uint16_t ed25519_mu[17] = {
	0x131B, 0x0A2C, 0xE5A3, 0xED9C, 0x29A7, 0x0863, 0x215D, 0x2106,
	0xFFEB, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
	0x000F,
};


#ifdef __AMIGA__
__attribute((section(".text")))
#endif
const ge25519 base_pre[16]
= {{
  {EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), },
  {EDX(0x0001, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), },
  {EDX(0x0001, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), },
  {EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), }},
{
  {EDX(0xD51A, 0x8F25), EDX(0x2D60, 0xC956), EDX(0xA7B2, 0x9525), EDX(0xC760, 0x692C), EDX(0xDC5C, 0xFDD6), EDX(0xE231, 0xC0A4), EDX(0x53FE, 0xCD6E), EDX(0x36D3, 0x2169), },
  {EDX(0x6658, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), EDX(0x6666, 0x6666), },
  {EDX(0x0001, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), EDX(0x0000, 0x0000), },
  {EDX(0xDDA3, 0xA5B7), EDX(0x8AB3, 0x6DDE), EDX(0x52F5, 0x7751), EDX(0x9F80, 0x20F0), EDX(0xE37D, 0x64AB), EDX(0x4E8E, 0x66EA), EDX(0x7665, 0xD78B), EDX(0x5F0F, 0x6787), }},
{
  {EDX(0x0A57, 0x1830), EDX(0x864C, 0x7ABA), EDX(0x625B, 0xFA71), EDX(0xC1DD, 0x886E), EDX(0xF909, 0xB7B0), EDX(0x4B87, 0xEA22), EDX(0x254A, 0x9A7C), EDX(0x1DDB, 0x3124), },
  {EDX(0x7FD7, 0x5E2D), EDX(0x2CD9, 0x924B), EDX(0x321C, 0x2BBE), EDX(0xAA66, 0x0A47), EDX(0x51F6, 0x3AC9), EDX(0x82FC, 0x69B7), EDX(0x33DB, 0x6CC9), EDX(0x984C, 0x3324), },
  {EDX(0xDE6B, 0x0278), EDX(0xA93D, 0x6374), EDX(0x99D1, 0x3392), EDX(0x6100, 0xEBD3), EDX(0x6292, 0x3B42), EDX(0xD1FA, 0x4098), EDX(0x7C57, 0x6B57), EDX(0xC579, 0x6986), },
  {EDX(0x4999, 0x1B4D), EDX(0x4E07, 0x0EB3), EDX(0xBB19, 0xEDF0), EDX(0xDABF, 0xA362), EDX(0x7E0F, 0x48A8), EDX(0x5640, 0x40E4), EDX(0x9C95, 0x74B5), EDX(0x7DC9, 0x1824), }},
{
  {EDX(0xDF8E, 0xFC90), EDX(0x156C, 0x3594), EDX(0xF56B, 0xCB6A), EDX(0x62CC, 0x9DB0), EDX(0x5E44, 0x01D3), EDX(0x205B, 0x1F8F), EDX(0xFEA7, 0x1BE5), EDX(0x9BD8, 0x07C7), },
  {EDX(0x35BB, 0xF507), EDX(0x4C07, 0x9D37), EDX(0x3A9C, 0x2165), EDX(0xD1BF, 0xA586), EDX(0x61D1, 0xFE03), EDX(0xDC34, 0x460C), EDX(0x8991, 0x6EBA), EDX(0xBD8C, 0x69EE), },
  {EDX(0x69E4, 0x9FBA), EDX(0xC59D, 0x5F9B), EDX(0x2327, 0x49D5), EDX(0x3C04, 0x58CF), EDX(0x02C9, 0x9A24), EDX(0x0C15, 0xB94E), EDX(0xCE42, 0x083A), EDX(0x1F45, 0x5010), },
  {EDX(0x0041, 0x48AA), EDX(0x156E, 0xD270), EDX(0x65F3, 0x8C08), EDX(0xA6F2, 0xB1FF), EDX(0xFA15, 0xF949), EDX(0xD879, 0xDBF0), EDX(0xDF81, 0xF665), EDX(0x7D7A, 0x4921), }},
{
  {EDX(0x0595, 0xE902), EDX(0xA78E, 0x05AD), EDX(0x30DB, 0x9801), EDX(0xE11B, 0xD83E), EDX(0x7FBB, 0x52F7), EDX(0xBF34, 0xE93F), EDX(0x9F95, 0x92D1), EDX(0xE290, 0x7AD6), },
  {EDX(0x08DC, 0x80B3), EDX(0x5279, 0x4C3C), EDX(0x290F, 0xC44C), EDX(0x3DD6, 0xBE64), EDX(0x484D, 0xEA9F), EDX(0x1185, 0x39D8), EDX(0xAD35, 0x0090), EDX(0x83AE, 0x12C9), },
  {EDX(0xEBB8, 0x4415), EDX(0x3C11, 0xE249), EDX(0xDCC2, 0x4C77), EDX(0x9AD6, 0xDC50), EDX(0xB8FF, 0xA0D8), EDX(0xD0D8, 0x1548), EDX(0xDDB1, 0x320A), EDX(0x6B96, 0x786E), },
  {EDX(0x92B6, 0xE3BD), EDX(0x76E9, 0x6EA5), EDX(0x2E4A, 0x71BE), EDX(0x0910, 0x42C2), EDX(0x274C, 0x0027), EDX(0x9875, 0x1A67), EDX(0x5826, 0xB030), EDX(0x0719, 0x48C3), }},
{
  {EDX(0x740B, 0x858C), EDX(0xB16B, 0xD31E), EDX(0xD721, 0xF470), EDX(0x391C, 0x9E4E), EDX(0xEE65, 0x9B26), EDX(0xA117, 0x202B), EDX(0x2389, 0x6B75), EDX(0xE96B, 0x02E1), },
  {EDX(0xDF18, 0x230E), EDX(0xB43B, 0xB8C3), EDX(0x61DC, 0x46EA), EDX(0x664C, 0x2D36), EDX(0xAA89, 0x51DD), EDX(0x05A4, 0x0236), EDX(0xB36D, 0x1AA9), EDX(0xD392, 0x49B2), },
  {EDX(0xC6F8, 0xAFC8), EDX(0x2263, 0xEBA3), EDX(0x44FB, 0x9105), EDX(0x282A, 0xAA16), EDX(0x1CE0, 0xF3F0), EDX(0xC23D, 0x6FB9), EDX(0x4522, 0x3C31), EDX(0xF6D5, 0x2E90), },
  {EDX(0x226E, 0xB6DE), EDX(0x7EF1, 0xCA05), EDX(0x35E8, 0xEE73), EDX(0x5EC8, 0x1127), EDX(0x6437, 0xC9CB), EDX(0x74D3, 0x20AF), EDX(0xE6F7, 0x94BC), EDX(0x24FD, 0x6B61), }},
{
  {EDX(0x6ED0, 0x31F4), EDX(0x6DE0, 0xAB08), EDX(0xA4D2, 0x118E), EDX(0x65A4, 0x15C5), EDX(0xABA8, 0xE377), EDX(0x2C3C, 0x8078), EDX(0x828A, 0x682E), EDX(0xCF08, 0x041A), },
  {EDX(0x4930, 0x411D), EDX(0x4C74, 0x42F6), EDX(0xDFEC, 0xC2EB), EDX(0xD5FC, 0x2C25), EDX(0x2526, 0x52C8), EDX(0x436D, 0x3152), EDX(0x6532, 0xD81A), EDX(0x8BC1, 0x0C88), },
  {EDX(0xECB0, 0xFA91), EDX(0x8E7E, 0xA10E), EDX(0x675D, 0x7A8C), EDX(0xB912, 0x70CA), EDX(0x36BE, 0xAEFA), EDX(0x2E89, 0x259A), EDX(0x855F, 0x3473), EDX(0x8EC1, 0x7945), },
  {EDX(0xD593, 0x9397), EDX(0xF445, 0xBD94), EDX(0xFC21, 0x3C7D), EDX(0xB3DA, 0x8634), EDX(0x5DBD, 0xAE58), EDX(0xD774, 0xEBCA), EDX(0x31C0, 0xFBB7), EDX(0x729E, 0x21D9), }},
{
  {EDX(0x42EA, 0xE14D), EDX(0xF3B1, 0x3B8B), EDX(0x2A15, 0x4A81), EDX(0xAC75, 0xC06B), EDX(0x5D58, 0x0662), EDX(0x70A3, 0x0FFE), EDX(0xAC15, 0x4B5B), EDX(0xB88C, 0x36F6), },
  {EDX(0xEB83, 0x8389), EDX(0xB866, 0x24CB), EDX(0x8950, 0x2A32), EDX(0x76A4, 0x5D7A), EDX(0x56E3, 0x2A0C), EDX(0xA273, 0x1998), EDX(0xE3E5, 0x3559), EDX(0x30A7, 0x34C4), },
  {EDX(0xA199, 0x4411), EDX(0x699B, 0x99A3), EDX(0xF885, 0x8B2D), EDX(0x1C28, 0xE887), EDX(0x9716, 0x4FF1), EDX(0xF6BB, 0xAE21), EDX(0x1CC1, 0x10AE), EDX(0x20DC, 0x5B5B), },
  {EDX(0x90A6, 0x6FFC), EDX(0x8C90, 0x8F48), EDX(0x2E2C, 0xD9EE), EDX(0xDF83, 0x47A4), EDX(0x4F8B, 0x7855), EDX(0xCD29, 0x415F), EDX(0x5B8D, 0xAD7E), EDX(0x245D, 0x4273), }},
{
  {EDX(0xB5DA, 0xD99D), EDX(0x1091, 0xA080), EDX(0xA658, 0xEAEC), EDX(0x1567, 0x63D5), EDX(0xF033, 0xC0FB), EDX(0x64E6, 0xB8E2), EDX(0x5088, 0xAE8F), EDX(0x89DA, 0x6113), },
  {EDX(0x582F, 0xEF70), EDX(0x1F27, 0xD115), EDX(0xE514, 0xFBE9), EDX(0xAEA0, 0x05E6), EDX(0xA831, 0xA44E), EDX(0x4159, 0x170F), EDX(0xA9CF, 0xF436), EDX(0x3B72, 0x0059), },
  {EDX(0x7DEF, 0x5C91), EDX(0x43B3, 0xB8F7), EDX(0xBCBF, 0x5A6E), EDX(0x7387, 0xF6F3), EDX(0x7572, 0x6780), EDX(0x8EB1, 0xB070), EDX(0xB8E5, 0x3045), EDX(0xE5C2, 0x5521), },
  {EDX(0x72B4, 0xC8C5), EDX(0xD858, 0xF735), EDX(0x22E3, 0x91BB), EDX(0x4ABC, 0x346A), EDX(0x9CFB, 0xFDF4), EDX(0x6B45, 0xB5D8), EDX(0xD235, 0xF175), EDX(0xB563, 0x5C92), }},
{
  {EDX(0x5395, 0x4D6A), EDX(0x29AA, 0x23AE), EDX(0x0A84, 0xF274), EDX(0x61E9, 0x0D75), EDX(0xD15C, 0xDBE1), EDX(0x18DD, 0x4B21), EDX(0x3B76, 0x11A9), EDX(0x17AB, 0x26FE), },
  {EDX(0x7B9B, 0x3D72), EDX(0xCBE1, 0xAD91), EDX(0x8C67, 0x976C), EDX(0x913A, 0x14DF), EDX(0x286C, 0xD083), EDX(0x91F4, 0x2EFF), EDX(0xD168, 0xFD1D), EDX(0x5575, 0x7707), },
  {EDX(0xA73A, 0xAFE9), EDX(0xDF03, 0x18EE), EDX(0x8077, 0x2A2E), EDX(0x76FE, 0xBEBA), EDX(0x1E2D, 0xFE12), EDX(0x7885, 0xFCC4), EDX(0xB1BF, 0x8B0E), EDX(0x2A9C, 0x2A9B), },
  {EDX(0x8A8C, 0x6A81), EDX(0x068C, 0x5AA5), EDX(0xBD11, 0xE594), EDX(0xB465, 0xF689), EDX(0xCD77, 0x201A), EDX(0xA18A, 0x26FA), EDX(0x9458, 0x89E4), EDX(0x4A95, 0x28FA), }},
{
  {EDX(0xB8A7, 0xC0EE), EDX(0x0862, 0x384E), EDX(0x4504, 0xF67A), EDX(0x1CA3, 0x4467), EDX(0x7A64, 0xB6BA), EDX(0xEF14, 0xEDAF), EDX(0x3EF6, 0x9FD7), EDX(0x9549, 0x68B3), },
  {EDX(0x9100, 0xD256), EDX(0x979F, 0xDEE4), EDX(0x6669, 0xFB28), EDX(0x0646, 0x54E6), EDX(0x9B02, 0x1306), EDX(0x3FE3, 0x330E), EDX(0x01E4, 0x9CDB), EDX(0x846C, 0x6C05), },
  {EDX(0x55F2, 0x7E64), EDX(0x8A06, 0xCBB1), EDX(0xF732, 0xB2EE), EDX(0x12DF, 0x7EF6), EDX(0x0548, 0xEBF8), EDX(0x45F6, 0x2280), EDX(0xE5C2, 0x58F2), EDX(0x5782, 0x5658), },
  {EDX(0x2378, 0xC7A1), EDX(0x402C, 0xBFC9), EDX(0xFA79, 0x18F0), EDX(0x49B3, 0x4272), EDX(0x7DC0, 0xF836), EDX(0x0DF8, 0x5F88), EDX(0xCFE5, 0x6E55), EDX(0x7141, 0x113D), }},
{
  {EDX(0xC574, 0x90A4), EDX(0x97CA, 0x2E9A), EDX(0xC8B5, 0xE59A), EDX(0x701E, 0x1044), EDX(0x6DF8, 0xAF6D), EDX(0x6C85, 0x3D09), EDX(0xC6D1, 0xC0E0), EDX(0x1024, 0x2226), },
  {EDX(0xF329, 0x9E12), EDX(0xCF86, 0x0525), EDX(0xEE13, 0x1124), EDX(0x3BC1, 0xBF20), EDX(0xD062, 0x52CA), EDX(0xC1B1, 0x916F), EDX(0x73A3, 0xC7D2), EDX(0x15AD, 0x33B3), },
  {EDX(0x39D6, 0x76E1), EDX(0xED1F, 0xFED0), EDX(0x3599, 0x1652), EDX(0xC547, 0xFCE2), EDX(0xAFB4, 0xD3AF), EDX(0x6477, 0xBFAE), EDX(0x2960, 0x9665), EDX(0xECF8, 0x7D40), },
  {EDX(0x96FC, 0x5389), EDX(0xC5C3, 0x23F1), EDX(0x4D4F, 0xEDC6), EDX(0xA92F, 0x4FB4), EDX(0x430D, 0xB31F), EDX(0x03D0, 0xEF9F), EDX(0x1528, 0x19AF), EDX(0xC550, 0x3FEA), }},
{
  {EDX(0x3909, 0xED86), EDX(0x1046, 0xA047), EDX(0xEA98, 0xA305), EDX(0xBEE5, 0x22FE), EDX(0xF257, 0xB243), EDX(0x0124, 0x1A9F), EDX(0xA31A, 0x08AF), EDX(0xE57C, 0x1385), },
  {EDX(0xCEF0, 0x6550), EDX(0xA530, 0xB6AF), EDX(0x778B, 0x116C), EDX(0xA629, 0x410F), EDX(0xB1B5, 0x6A05), EDX(0xFB98, 0x6C7C), EDX(0x781B, 0x053A), EDX(0x0961, 0x1352), },
  {EDX(0x2C8C, 0xD991), EDX(0x43A3, 0x35AF), EDX(0x9963, 0x26C4), EDX(0x3B6A, 0xEC47), EDX(0x995E, 0x6F5C), EDX(0x7F84, 0x268A), EDX(0x0652, 0xD877), EDX(0x5CE1, 0x2914), },
  {EDX(0xF9E5, 0x1E79), EDX(0x34C3, 0x8495), EDX(0xBE3A, 0xAC3D), EDX(0xCC7E, 0x9BEF), EDX(0x8960, 0x2D50), EDX(0x252A, 0xFC79), EDX(0x8B2D, 0x5389), EDX(0x8C67, 0x5AF7), }},
{
  {EDX(0xA44E, 0x9AE4), EDX(0xF579, 0x54C2), EDX(0xA862, 0x0391), EDX(0xF969, 0xB680), EDX(0x8CFA, 0x14DB), EDX(0x33C8, 0x99AC), EDX(0x77E1, 0xC399), EDX(0x72D9, 0x701C), },
  {EDX(0x9F35, 0xD038), EDX(0xAE16, 0xE44D), EDX(0xC316, 0x7A3F), EDX(0xA53B, 0x84CE), EDX(0xACC6, 0x71D6), EDX(0x3EC9, 0xB99D), EDX(0xF88E, 0xB137), EDX(0xB9EE, 0x36BA), },
  {EDX(0x97B0, 0xFD06), EDX(0xFE5C, 0xC957), EDX(0x076E, 0xF7A0), EDX(0x102D, 0xD831), EDX(0xC337, 0xB0FB), EDX(0x7A71, 0xFCDE), EDX(0xFF01, 0x21E8), EDX(0x5560, 0x37C3), },
  {EDX(0x2DDC, 0x2589), EDX(0xC8E3, 0xA172), EDX(0x9C6D, 0xE8F2), EDX(0xDE55, 0xBC8D), EDX(0xE376, 0x761F), EDX(0x7C82, 0x9974), EDX(0xFE39, 0xD720), EDX(0x5D00, 0x7E7F), }},
{
  {EDX(0x4C67, 0x58CB), EDX(0x7047, 0x2E28), EDX(0x62BA, 0x8E07), EDX(0x1B2C, 0xB9D8), EDX(0x57ED, 0xAF5E), EDX(0x8080, 0x8148), EDX(0xCAF9, 0x8B10), EDX(0x015C, 0x7C7D), },
  {EDX(0xFBA4, 0x526E), EDX(0x5556, 0xCF27), EDX(0x6E55, 0x0CDF), EDX(0x4148, 0xE460), EDX(0x20FD, 0xC864), EDX(0x67AF, 0xBB96), EDX(0x3D61, 0xDED1), EDX(0xF31E, 0x2281), },
  {EDX(0x91FE, 0x95F1), EDX(0x2871, 0xD77C), EDX(0x379F, 0x83CF), EDX(0xC048, 0x4F1E), EDX(0xA957, 0x3105), EDX(0x201B, 0x7160), EDX(0x7674, 0x8BFB), EDX(0xE1C4, 0x505F), },
  {EDX(0xC1A8, 0x0E7E), EDX(0x2F69, 0x716F), EDX(0xB65C, 0x9F13), EDX(0xD2DB, 0xB655), EDX(0x68BE, 0xA179), EDX(0x2A4C, 0x62D7), EDX(0x30C9, 0x7227), EDX(0xE33E, 0x4CDA), }},
{
  {EDX(0xEDA4, 0x90B9), EDX(0x5053, 0x5A7C), EDX(0xBD8A, 0xE7C5), EDX(0x0876, 0x1B34), EDX(0x85BE, 0x1D25), EDX(0x0D7D, 0xCEC4), EDX(0x511D, 0x2CD4), EDX(0xF3FE, 0x1670), },
  {EDX(0x1EC5, 0xD2CC), EDX(0xE9B7, 0xC73C), EDX(0x8E0D, 0x5E06), EDX(0x61A6, 0x16D2), EDX(0x3EA4, 0x9B85), EDX(0xEE10, 0xE138), EDX(0xE055, 0x7EA2), EDX(0x3C41, 0x0A73), },
  {EDX(0xBA38, 0xE181), EDX(0x6E5B, 0xC362), EDX(0x9F4B, 0xB20C), EDX(0xDA92, 0xBD20), EDX(0xE085, 0x0764), EDX(0xE58F, 0xB2A6), EDX(0xB8A6, 0x8D57), EDX(0xEF8B, 0x7E2C), },
  {EDX(0x83CC, 0x8699), EDX(0xE460, 0x2EE1), EDX(0x6FB5, 0x80ED), EDX(0x64A5, 0xCBA0), EDX(0x084F, 0x5595), EDX(0x973C, 0x1563), EDX(0x2F10, 0x3768), EDX(0xC79D, 0x47D0), }
}};

static void setzero(ed_t *r) {
#if (EDSIZE == 8)
	r[0] = 0;
	r[1] = 0;
	r[2] = 0;
	r[3] = 0;
	r[4] = 0;
	r[5] = 0;
	r[6] = 0;
	r[7] = 0;
#else
	for (short i = 0; i < EDSIZE; i++)
		r[i] = 0;
#endif
}

/* The byte buffers already hold the limbs in little endian order, so one
 * 16 bit load plus a byte swap replaces two loads, a shift and an or. */
static inline uint16_t le16(uint16_t v) {
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
	return __builtin_bswap16(v);
#else
	return v;
#endif
}

void ed25519_from32bytes(uint16_t r[32], const uint8_t x[32]) {
	int i;
	uint16_t t[32];
	typedef uint16_t __attribute__((may_alias)) u16a;
	u16a const *w = (u16a const *) x;
	for (i = 0; i < 16; ++i)
		t[i] = le16(w[i]);
	for (; i < 32; ++i)
		t[i] = 0;
	barrett_reduce(r, t);
}

void ed25519_from64bytes(uint16_t r[32], const uint8_t x[64]) {
	uint16_t t[32];
	typedef uint16_t __attribute__((may_alias)) u16a;
	u16a const *w = (u16a const *) x;
	for (short i = 0; i < 32; ++i)
		t[i] = le16(w[i]);
	barrett_reduce(r, t);
}

void ge25519_pack(uint8_t r[32], const ge25519 *p) {
	ed25519 tx, ty, zi;
	recip16(zi, p->z);
	edmul(tx, p->x, zi);
	edmul(ty, p->y, zi);
	pack16(r, ty);
	r[31] ^= (tx[0] & 1) << 7;
}

/* Subtract the group order once if w >= m (w holds 16 little endian limbs). */
static void reduce16(uint16_t w[16]) {
	uint16_t t[16];
	int32_t borrow = 0;
	for (int i = 0; i < 16; ++i) {
		int32_t d = (int32_t) w[i] - ed25519_m[i] - borrow;
		t[i] = (uint16_t) d;
		borrow = d < 0;
	}
	if (!borrow)
		for (int i = 0; i < 16; ++i)
			w[i] = t[i];
}

/* Same reduction for the byte limb representation used by the callers. */
void ed25519_reduce_add_sub(uint16_t r[32])
{
	uint16_t w[16];
	for (int i = 0; i < 16; ++i)
		w[i] = (uint16_t) (r[2 * i] | (r[2 * i + 1] << 8));
	reduce16(w);
	reduce16(w);
	for (int i = 0; i < 16; ++i) {
		r[2 * i] = (uint16_t) (w[i] & 0xff);
		r[2 * i + 1] = (uint16_t) (w[i] >> 8);
	}
}

/* Reduce coefficients of x before calling barrett_reduce */
void barrett_reduce(uint16_t r[32], const uint16_t x[32]) {
	/* See HAC, Alg. 14.42, computed with 16 bit limbs */
	enum { L = 16 };
	int i, j;
	uint16_t q2[2 * L + 2];
	uint16_t r2[L + 2];
	uint16_t *q3 = q2 + L + 1;

	for (i = 0; i < 2 * L + 2; ++i)
		q2[i] = 0;
	for (i = 0; i < L + 2; ++i)
		r2[i] = 0;

	for (i = 0; i < L + 1; i++) {
		uint32_t u = 0;
		uint16_t *q2p = q2 + L - 1;
		uint16_t const *xp = x + (2 * L - 2 - i);
		for (j = L - 1 - i; j < L + 1; j++) {
			u += *q2p;
			u += (uint32_t) ed25519_mu[i] * *xp++;
			*q2p++ = (uint16_t) u;
			u >>= 16;
		}
		*q2p += (uint16_t) u;
	}

	for (i = 0; i < L; i++) {
		uint32_t u = 0;
		uint16_t *r2p = r2 + i;
		uint16_t const *q3p = q3;
		for (j = 0; j < L + 1 - i; j++) {
			u += *r2p;
			u += (uint32_t) ed25519_m[i] * *q3p++;
			*r2p++ = (uint16_t) u;
			u >>= 16;
		}
		*r2p += (uint16_t) u;
	}

	uint32_t pb = 0;
	uint16_t w[L];
	for (i = 0; i < L; i++) {
		pb += r2[i];
		w[i] = (uint16_t) (((uint32_t) x[i] - pb) & 0xffff);
		pb = (uint32_t) x[i] < pb;
	}
	reduce16(w);
	reduce16(w);
	for (i = 0; i < L; i++) {
		r[2 * i] = (uint16_t) (w[i] & 0xff);
		r[2 * i + 1] = (uint16_t) (w[i] >> 8);
	}
}

static inline void setneutral(ge25519 *r) {
	setzero(r->x);
	setone(r->y);
	setone(r->z);
	setzero(r->t);
}

void add_p1p1(ge25519 *r, const ge25519 *p, const ge25519 *q) {
	ed25519 a, b, c, d, t;

	edsub(b, p->y, p->x); /* A = (Y1-X1)*(Y2-X2) */
	edsub(t, q->y, q->x);
	edmul(a, b, t);
	edadd(c, p->x, p->y); /* B = (Y1+X1)*(Y2+X2) */
	edadd(t, q->x, q->y);
	edmul(b, c, t);
	edmul(d, p->t, q->t); /* C = T1*k*T2 */
	edmul(c, d, ge25519_ec2d);
	edmul(d, p->z, q->z); /* D = Z1*2*Z2 */
	edadd(d, d, d);
	edsub(r->x, b, a); /* E = B-A */
	edsub(r->t, d, c); /* F = D-C */
	edadd(r->z, d, c); /* G = D+C */
	edadd(r->y, b, a); /* H = B+A */
}

/* Same, but q->t already contains 2*d*T2, so C = T1 * q->t and the
 * multiplication by 2*d disappears from the inner loop.  p must be an
 * ordinary point, i.e. only the added table points are scaled. */
static void add_p1p1_pre(ge25519 *r, const ge25519 *p, const ge25519 *q) {
	ed25519 a, b, c, d, t;

	edsub(b, p->y, p->x);
	edsub(t, q->y, q->x);
	edmul(a, b, t);
	edadd(c, p->x, p->y);
	edadd(t, q->x, q->y);
	edmul(b, c, t);
	edmul(c, p->t, q->t);
	edmul(d, p->z, q->z);
	edadd(d, d, d);
	edsub(r->x, b, a);
	edsub(r->t, d, c);
	edadd(r->z, d, c);
	edadd(r->y, b, a);
}

/* Scale the T coordinate of every table entry by 2*d. */
static void scale_table(ge25519 t[16]) {
	ed25519 tmp;
	for (int i = 1; i < 8; i += 2) {
		edmul(tmp, t[i].t, ge25519_ec2d);
		for (int j = 0; j < EDSIZE; ++j)
			t[i].t[j] = tmp[j];
	}
}

/* Scaled copy of the base table, built on first use. */
static ge25519 base_pre2d[16];
static int base_pre2d_ok;

static ge25519 const *base_table() {
	if (!base_pre2d_ok) {
		for (int i = 0; i < 16; ++i)
			base_pre2d[i] = base_pre[i];
		scale_table(base_pre2d);
		base_pre2d_ok = 1;
	}
	return base_pre2d;
}

/* See http://www.hyperelliptic.org/EFD/g1p/auto-twisted-extended-1.html#doubling-dbl-2008-hwcd */
static void dbl_p1p1(ge25519 *r, const ge25519_p2 *p) {
	ed25519 a, b, c, d;
	edsquare(a, p->x);
	edsquare(b, p->y);
	edsquare(c, p->z);
	edadd(c, c, c);

	edadd(r->x, p->x, p->y);
	edsquare(d, r->x);
	edsub(r->x, d, a);
	edsub(r->x, r->x, b);

	edsub(d, zero, a);
	edadd(r->z, d, b);
	edsub(r->t, r->z, c);
	edsub(r->y, d, b);
}

void p1p1_to_p2(ge25519_p2 *r, const ge25519 *p) {
	edmul(r->x, p->x, p->t);
	edmul(r->y, p->y, p->z);
	edmul(r->z, p->z, p->t);
}

static void p1p1_to_p3(ge25519 *r, const ge25519 *p) {
	p1p1_to_p2((ge25519_p2*) r, p);
	edmul(r->t, p->x, p->y);
}

/* Negate an extended point: -P = (-X, Y, Z, -T). */
static void negate(ge25519 *p) {
	ed25519 n;
	edsub(n, zero, p->x);
	for (int i = 0; i < EDSIZE; ++i)
		p->x[i] = n[i];
	edsub(n, zero, p->t);
	for (int i = 0; i < EDSIZE; ++i)
		p->t[i] = n[i];
}

/* Add q, negated if asked, using plain tables. */
static void add_signed(ge25519 *r, const ge25519 *p, int np, const ge25519 *q, int nq) {
	ge25519 a, b;
	if (!np && !nq) {
		add_p1p1(r, p, q);
		return;
	}
	a = *p;
	b = *q;
	if (np)
		negate(&a);
	if (nq)
		negate(&b);
	add_p1p1(r, &a, &b);
}

/* Add q from a scaled table, negated if asked. */
static void add_pre_signed(ge25519 *r, const ge25519 *p, const ge25519 *q, int nq) {
	if (!nq) {
		add_p1p1_pre(r, p, q);
		return;
	}
	ge25519 t = *q;
	negate(&t);
	add_p1p1_pre(r, p, &t);
}

typedef struct {
	uint8_t pos;
	int8_t d;
} wnaf_digit;

/* Width 4 non adjacent form: odd digits in [-7,7], about 52 of them. */
static int wnaf(wnaf_digit out[80], const uint16_t s[32]) {
	uint32_t k[8];
	for (int i = 0; i < 8; ++i)
		k[i] = (uint32_t) s[4 * i] | ((uint32_t) s[4 * i + 1] << 8)
				| ((uint32_t) s[4 * i + 2] << 16) | ((uint32_t) s[4 * i + 3] << 24);

	int n = 0;
	int pos = 0;
	for (;;) {
		uint32_t nz = k[0] | k[1] | k[2] | k[3] | k[4] | k[5] | k[6] | k[7];
		if (!nz)
			break;
		if (k[0] & 1) {
			int d = (int) (k[0] & 15);
			if (d >= 8)
				d -= 16;
			if (d > 0) {
				uint32_t borrow = (uint32_t) d;
				for (int i = 0; i < 8 && borrow; ++i) {
					uint32_t v = k[i] - borrow;
					borrow = v > k[i];
					k[i] = v;
				}
			} else {
				uint32_t carry = (uint32_t) -d;
				for (int i = 0; i < 8 && carry; ++i) {
					uint32_t v = k[i] + carry;
					carry = v < carry;
					k[i] = v;
				}
			}
			out[n].pos = (uint8_t) pos;
			out[n].d = (int8_t) d;
			++n;
		}
		uint32_t carry = 0;
		for (int i = 7; i >= 0; --i) {
			uint32_t v = k[i];
			k[i] = (v >> 1) | (carry << 31);
			carry = v & 1;
		}
		++pos;
	}
	return n;
}

/* s * B using the odd multiples of the base table. */
static void pre_wnaf(ge25519 *r, const uint16_t s[32]) {
	wnaf_digit d[80];
	ge25519 tp1p1;
	ge25519 const *tab = base_table();

	int n = wnaf(d, s);
	if (!n) {
		setneutral(r);
		return;
	}

	int top = d[n - 1].pos;
	int di = n - 1;
	int v = d[di].d;
	*r = base_pre[v < 0 ? -v : v];
	if (v < 0)
		negate(r);
	--di;

	for (int pos = top - 1; pos >= 0; --pos) {
		dbl_p1p1(&tp1p1, (ge25519_p2*) r);
		if (di >= 0 && d[di].pos == pos) {
			v = d[di].d;
			p1p1_to_p3(r, &tp1p1);
			add_pre_signed(&tp1p1, r, &tab[v < 0 ? -v : v], v < 0);
			--di;
		}
		p1p1_to_p2((ge25519_p2*) r, &tp1p1);
	}
	edmul(r->t, tp1p1.x, tp1p1.y);
}

void ge25519_scalarmult_vartime_base(ge25519 *r, const uint16_t s[32]) {
	pre_wnaf(r, s);
}

/* 1P .. 7P, only the odd multiples are used. */
static void precalc(ge25519 pre[16], ge25519 const *p1) {
	ge25519 tp1p1;
	setneutral(pre);
	pre[1] = *p1;
	dbl_p1p1(&tp1p1, (ge25519_p2*) p1);
	p1p1_to_p3(&pre[2], &tp1p1);
	add_p1p1(&tp1p1, &pre[1], &pre[2]);
	p1p1_to_p3(&pre[3], &tp1p1);
	dbl_p1p1(&tp1p1, (ge25519_p2*) &pre[2]);
	p1p1_to_p3(&pre[4], &tp1p1);
	add_p1p1(&tp1p1, &pre[4], &pre[1]);
	p1p1_to_p3(&pre[5], &tp1p1);
	dbl_p1p1(&tp1p1, (ge25519_p2*) &pre[3]);
	p1p1_to_p3(&pre[6], &tp1p1);
	add_p1p1(&tp1p1, &pre[6], &pre[1]);
	p1p1_to_p3(&pre[7], &tp1p1);
}

/* s1 * P + s2 * B. */
static void pre2_wnaf(ge25519 *r, ge25519 pre1[16], const uint16_t s1[32], const uint16_t s2[32]) {
	wnaf_digit d1[80], d2[80];
	ge25519 tp1p1;
	ge25519 const *tab2 = base_table();

	int n1 = wnaf(d1, s1);
	int n2 = wnaf(d2, s2);
	if (!n1 && !n2) {
		setneutral(r);
		return;
	}

	int i1 = n1 - 1, i2 = n2 - 1;
	int p1 = i1 >= 0 ? d1[i1].pos : -1;
	int p2 = i2 >= 0 ? d2[i2].pos : -1;
	int top;

	if (p1 == p2) {
		int a = d1[i1].d, b = d2[i2].d;
		add_signed(&tp1p1, &pre1[a < 0 ? -a : a], a < 0, &base_pre[b < 0 ? -b : b], b < 0);
		p1p1_to_p2((ge25519_p2*) r, &tp1p1);
		top = p1;
		--i1;
		--i2;
	} else if (p1 > p2) {
		int a = d1[i1].d;
		*r = pre1[a < 0 ? -a : a];
		if (a < 0)
			negate(r);
		top = p1;
		--i1;
	} else {
		int b = d2[i2].d;
		*r = base_pre[b < 0 ? -b : b];
		if (b < 0)
			negate(r);
		top = p2;
		--i2;
	}

	scale_table(pre1);

	for (int pos = top - 1; pos >= 0; --pos) {
		dbl_p1p1(&tp1p1, (ge25519_p2*) r);
		if (i1 >= 0 && d1[i1].pos == pos) {
			int v = d1[i1].d;
			p1p1_to_p3(r, &tp1p1);
			add_pre_signed(&tp1p1, r, &pre1[v < 0 ? -v : v], v < 0);
			--i1;
		}
		if (i2 >= 0 && d2[i2].pos == pos) {
			int v = d2[i2].d;
			p1p1_to_p3(r, &tp1p1);
			add_pre_signed(&tp1p1, r, &tab2[v < 0 ? -v : v], v < 0);
			--i2;
		}
		p1p1_to_p2((ge25519_p2*) r, &tp1p1);
	}
	edmul(r->t, tp1p1.x, tp1p1.y);
}

//perform mult + add in one step
void ge25519_scalarmult_vartime2(ge25519 *r, const ge25519 *p1, const uint16_t s1[32], const uint16_t s2[32]) {
#ifdef __AMIGA__
	// to work without a valid A4 register
	struct ExecBase * SysBase = *(struct ExecBase **)4;
#endif

	ge25519 * pre1 = (ge25519 *)AllocVec(sizeof(ge25519) * 16, MEMF_ANY);
	if (pre1) {
		precalc(pre1, p1);
		pre2_wnaf(r, pre1, s1, s2);
		memset(pre1, 0, sizeof(ge25519) * 16);
		FreeVec(pre1);
	}
}

#ifdef __cplusplus
}
#endif
