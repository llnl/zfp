#include <limits.h>

static void _t2(fwd_xform, Int, DIMS)(Int* p);

/* private functions ------------------------------------------------------- */

/* pad partial block of width n <= 4 and stride s */
static void
_t1(pad_block, Scalar)(Scalar* p, size_t n, ptrdiff_t s)
{
  switch (n) {
    case 0:
      p[0 * s] = 0;
      fallthrough_
    case 1:
      p[1 * s] = p[0 * s];
      fallthrough_
    case 2:
      p[2 * s] = p[1 * s];
      fallthrough_
    case 3:
      p[3 * s] = p[0 * s];
      fallthrough_
    default:
      break;
  }
}

/* forward lifting transform of 4-vector */
static void
_t1(fwd_lift, Int)(Int* p, ptrdiff_t s)
{
  Int x, y, z, w;
  x = *p; p += s;
  y = *p; p += s;
  z = *p; p += s;
  w = *p; p += s;

  /*
  ** non-orthogonal transform
  **        ( 4  4  4  4) (x)
  ** 1/16 * ( 5  1 -1 -5) (y)
  **        (-4  4  4 -4) (z)
  **        (-2  6 -6  2) (w)
  */
  x += w; x >>= 1; w -= x;
  z += y; z >>= 1; y -= z;
  x += z; x >>= 1; z -= x;
  w += y; w >>= 1; y -= w;
  w += y >> 1; y -= w >> 1;

  p -= s; *p = w;
  p -= s; *p = z;
  p -= s; *p = y;
  p -= s; *p = x;
}

#if ZFP_ROUNDING_MODE == ZFP_ROUND_FIRST
/* bias values such that truncation is equivalent to round to nearest */
static void
_t1(fwd_round, Int)(Int* iblock, uint n, uint maxprec)
{
  /* add or subtract 1/6 ulp to unbias errors */
  if (maxprec < (uint)(CHAR_BIT * sizeof(Int))) {
    Int bias = (NBMASK >> 2) >> maxprec;
    if (maxprec & 1u)
      do *iblock++ += bias; while (--n);
    else
      do *iblock++ -= bias; while (--n);
  }
}
#endif

/* map two's complement signed integer to negabinary unsigned integer */
static UInt
_t1(int2uint, Int)(Int x)
{
  return ((UInt)x + NBMASK) ^ NBMASK;
}

/* reorder signed coefficients and convert to unsigned integer */
static void
_t1(fwd_order, Int)(UInt* ublock, const Int* iblock, const uchar* perm, uint n)
{
  do
    *ublock++ = _t1(int2uint, Int)(iblock[*perm++]);
  while (--n);
}

/* count leading zeros of non-zero UInt */
inline_ uint
_t1(zfp_clz, UInt)(UInt x)
{
  if (sizeof(UInt) == 4) {
#if defined(__GNUC__) || defined(__clang__)
    return (uint)__builtin_clz((unsigned int)(uint32)x);
#elif defined(_MSC_VER)
    unsigned long index;
    _BitScanReverse(&index, (unsigned long)(uint32)x);
    return 31u - (uint)index;
#else
    uint32 v = (uint32)x;
    uint n = 0;
    if (!(v & 0xffff0000u)) { n += 16; v <<= 16; }
    if (!(v & 0xff000000u)) { n += 8;  v <<= 8;  }
    if (!(v & 0xf0000000u)) { n += 4;  v <<= 4;  }
    if (!(v & 0xc0000000u)) { n += 2;  v <<= 2;  }
    if (!(v & 0x80000000u)) { n += 1;            }
    return n;
#endif
  }
  else {
#if defined(__GNUC__) || defined(__clang__)
    return (uint)__builtin_clzll((unsigned long long)(uint64)x);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
    unsigned long index;
    _BitScanReverse64(&index, (unsigned __int64)(uint64)x);
    return 63u - (uint)index;
#else
    uint64 v = (uint64)x;
    uint n = 0;
    if (!(v & UINT64C(0xffffffff00000000))) { n += 32; v <<= 32; }
    if (!(v & UINT64C(0xffff000000000000))) { n += 16; v <<= 16; }
    if (!(v & UINT64C(0xff00000000000000))) { n += 8;  v <<= 8;  }
    if (!(v & UINT64C(0xf000000000000000))) { n += 4;  v <<= 4;  }
    if (!(v & UINT64C(0xc000000000000000))) { n += 2;  v <<= 2;  }
    if (!(v & UINT64C(0x8000000000000000))) { n += 1;            }
    return n;
#endif
  }
}

#if DIMS == 1
/* precomputed (new_n << 12) | (out_len << 8) | out_word for size == 4, n in [0..3], x in [0..15] */
static const uint16 pack4_lut[64] = {
  0x0100u, 0x1303u, 0x2405u, 0x250fu, 0x3509u, 0x3617u, 0x361du, 0x373fu,
  0x4401u, 0x4507u, 0x450du, 0x461fu, 0x4519u, 0x4637u, 0x463du, 0x477fu,
  0x1200u, 0x1201u, 0x2406u, 0x2407u, 0x350au, 0x350bu, 0x361eu, 0x361fu,
  0x4402u, 0x4403u, 0x450eu, 0x450fu, 0x451au, 0x451bu, 0x463eu, 0x463fu,
  0x2300u, 0x2301u, 0x2302u, 0x2303u, 0x350cu, 0x350du, 0x350eu, 0x350fu,
  0x4404u, 0x4405u, 0x4406u, 0x4407u, 0x451cu, 0x451du, 0x451eu, 0x451fu,
  0x3400u, 0x3401u, 0x3402u, 0x3403u, 0x3404u, 0x3405u, 0x3406u, 0x3407u,
  0x4408u, 0x4409u, 0x440au, 0x440bu, 0x440cu, 0x440du, 0x440eu, 0x440fu
};
#endif

/* pack one bit plane for size <= 32 (max 2*size - 1 <= 63 bits) into a uint64 */
inline_ uint64
pack_plane(uint64 x, uint* n_ptr, uint size, uint* len_ptr)
{
  uint nn = *n_ptr;
  uint64 mask = ((uint64)1 << nn) - 1;
  uint64 out_word = x & mask;
  uint out_len = nn;
  uint64 rem = x >> nn;

  while (nn < size) {
    if (!rem) {
      out_len++;
      break;
    }
    out_word |= (uint64)1 << out_len;
    out_len++;
    {
      uint rem_slots = size - 1 - nn;
      uint tz = zfp_ctz64(rem);
      if (tz < rem_slots) {
        out_len += tz;
        out_word |= (uint64)1 << out_len;
        out_len++;
        rem >>= tz + 1;
        nn += tz + 1;
      }
      else {
        out_len += rem_slots;
        nn = size;
        break;
      }
    }
  }

  *n_ptr = nn;
  *len_ptr = out_len;
  return out_word;
}

/* compress sequence of size <= 64 unsigned integers */
static uint
_t1(encode_few_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, const UInt* restrict_ data, uint size)
{
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint bits = maxbits;
  uint i, k = intprec, n = 0;
  UInt or_all = 0;

  for (i = 0; i < size; i++)
    or_all |= data[i];

  /* fast single-register path for 1D blocks fitting in one 64-bit word */
#if DIMS == 1
  if (size == 4 && maxbits <= 64) {
    UInt u0 = data[0], u1 = data[1], u2 = data[2], u3 = data[3];
    uint64 blk_word = 0;
    uint blk_len = 0;
    uint skip = or_all ? _t1(zfp_clz, UInt)(or_all) : intprec;
    skip = MIN(skip, k - kmin);
    skip = MIN(skip, bits);
    blk_len += skip;
    bits -= skip;
    k -= skip;

    while (bits && k > kmin && n < 4) {
      uint x, entry, plen, take;
      uint64 pword;
      k--;
      x = ((uint)((u0 >> k) & 1u))
        | ((uint)((u1 >> k) & 1u) << 1)
        | ((uint)((u2 >> k) & 1u) << 2)
        | ((uint)((u3 >> k) & 1u) << 3);
      entry = pack4_lut[(n << 4) | x];
      pword = entry & 0x7fu;
      plen = (entry >> 8) & 0x7u;
      n = entry >> 12;
      take = MIN(plen, bits);
      blk_word |= pword << blk_len;
      blk_len += take;
      bits -= take;
    }

    while (bits && k > kmin) {
      uint64 x;
      uint take;
      k--;
      x = (uint64)((u0 >> k) & 1u)
        | ((uint64)((u1 >> k) & 1u) << 1)
        | ((uint64)((u2 >> k) & 1u) << 2)
        | ((uint64)((u3 >> k) & 1u) << 3);
      take = MIN(4u, bits);
      blk_word |= x << blk_len;
      blk_len += take;
      bits -= take;
    }

    if (blk_len)
      stream_write_bits(stream, blk_word, blk_len);
    return blk_len;
  }
#endif

  /* make a copy of bit stream to avoid aliasing */
  {
    bitstream s = *stream;
    uint skip = or_all ? _t1(zfp_clz, UInt)(or_all) : intprec;
    skip = MIN(skip, k - kmin);
    skip = MIN(skip, bits);
    if (skip) {
      stream_pad(&s, skip);
      k -= skip;
      bits -= skip;
    }

    if (size <= 32) {
      /* active group-test loop: pack each plane into one uint64 */
      while (bits && k > kmin && n < size) {
        uint64 x = 0, pword;
        uint plen, take;
        k--;
        for (i = 0; i < size; i++)
          x |= (uint64)((data[i] >> k) & 1u) << i;
        pword = pack_plane(x, &n, size, &plen);
        take = MIN(plen, bits);
        stream_write_bits(&s, pword, take);
        bits -= take;
      }
    }
    else {
      /* 3D (size == 64): CTZ run-length encode */
      while (bits && k > kmin && n < size) {
        uint64 x = 0;
        uint m;
        k--;
        for (i = 0; i < size; i++)
          x |= (uint64)((data[i] >> k) & 1u) << i;
        m = MIN(n, bits);
        bits -= m;
        x = stream_write_bits(&s, x, m);
        while (bits && n < size) {
          if (!x) {
            bits--;
            stream_write_bit(&s, 0);
            break;
          }
          {
            uint rem_slots = size - 1 - n;
            uint tz = zfp_ctz64(x);
            if (tz < rem_slots) {
              uint run = tz + 2;
              uint take = MIN(run, bits);
              uint64 val = (uint64)1 | ((uint64)1 << (tz + 1));
              stream_write_bits(&s, val, take);
              bits -= take;
              x >>= tz + 1;
              n += tz + 1;
            }
            else {
              uint run = rem_slots + 1;
              uint take = MIN(run, bits);
              stream_write_bits(&s, 1, take);
              bits -= take;
              n = size;
              break;
            }
          }
        }
      }
    }

    /* saturated loop: all size coefficients are active */
    while (bits && k > kmin) {
      uint64 x = 0;
      uint m = MIN(size, bits);
      k--;
      for (i = 0; i < size; i++)
        x |= (uint64)((data[i] >> k) & 1u) << i;
      stream_write_bits(&s, x, m);
      bits -= m;
    }

    *stream = s;
    return maxbits - bits;
  }
}

/* compress sequence of size > 64 unsigned integers */
static uint
_t1(encode_many_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, const UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint bits = maxbits;
  uint i, k, m, n, c;

  /* encode one bit plane at a time from MSB to LSB */
  for (k = intprec, n = 0; bits && k-- > kmin;) {
    /* step 1: encode first n bits of bit plane #k */
    m = MIN(n, bits);
    bits -= m;
    for (i = 0; i < m; i++)
      stream_write_bit(&s, (data[i] >> k) & 1u);
    /* step 2: count remaining one-bits in bit plane */
    c = 0;
    for (i = m; i < size; i++)
      c += (data[i] >> k) & 1u;
    /* step 3: unary run-length encode remainder of bit plane */
    for (; bits && n < size; n++) {
      bits--;
      if (stream_write_bit(&s, !!c)) {
        /* positive group test (c > 0); scan for one-bit */
        for (c--; bits && n < size - 1; n++) {
          bits--;
          if (stream_write_bit(&s, (data[n] >> k) & 1u))
            break;
        }
      }
      else {
        /* negative group test (c == 0); done with bit plane */
        break;
      }
    }
  }

  *stream = s;
  return maxbits - bits;
}

/* compress sequence of size <= 64 unsigned integers with no rate constraint */
static uint
_t1(encode_few_ints_prec, UInt)(bitstream* restrict_ stream, uint maxprec, const UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  bitstream_offset offset = stream_wtell(&s);
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint i, k = intprec, n = 0;
  UInt or_all = 0;
  uint skip;

  for (i = 0; i < size; i++)
    or_all |= data[i];

  skip = or_all ? _t1(zfp_clz, UInt)(or_all) : intprec;
  skip = MIN(skip, k - kmin);
  if (skip) {
    stream_pad(&s, skip);
    k -= skip;
  }

  if (size <= 32) {
    /* active group-test loop: pack each plane into one uint64 */
#if DIMS == 1
    UInt u0 = data[0], u1 = data[1], u2 = data[2], u3 = data[3];
    while (k > kmin && n < 4) {
      uint x, entry;
      k--;
      x = ((uint)((u0 >> k) & 1u))
        | ((uint)((u1 >> k) & 1u) << 1)
        | ((uint)((u2 >> k) & 1u) << 2)
        | ((uint)((u3 >> k) & 1u) << 3);
      entry = pack4_lut[(n << 4) | x];
      n = entry >> 12;
      stream_write_bits(&s, entry & 0x7fu, (entry >> 8) & 0x7u);
    }
    while (k > kmin) {
      uint64 x;
      k--;
      x = (uint64)((u0 >> k) & 1u)
        | ((uint64)((u1 >> k) & 1u) << 1)
        | ((uint64)((u2 >> k) & 1u) << 2)
        | ((uint64)((u3 >> k) & 1u) << 3);
      stream_write_bits(&s, x, 4);
    }
    *stream = s;
    return (uint)(stream_wtell(&s) - offset);
#else
    while (k > kmin && n < size) {
      uint64 x = 0, pword;
      uint plen;
      k--;
      for (i = 0; i < size; i++)
        x |= (uint64)((data[i] >> k) & 1u) << i;
      pword = pack_plane(x, &n, size, &plen);
      stream_write_bits(&s, pword, plen);
    }
#endif
  }
  else {
    /* 3D (size == 64): CTZ run-length encode */
    while (k > kmin && n < size) {
      uint64 x = 0;
      k--;
      for (i = 0; i < size; i++)
        x |= (uint64)((data[i] >> k) & 1u) << i;
      x = stream_write_bits(&s, x, n);
      while (n < size) {
        if (!x) {
          stream_write_bit(&s, 0);
          break;
        }
        {
          uint rem_slots = size - 1 - n;
          uint tz = zfp_ctz64(x);
          if (tz < rem_slots) {
            uint64 val = (uint64)1 | ((uint64)1 << (tz + 1));
            stream_write_bits(&s, val, tz + 2);
            x >>= tz + 1;
            n += tz + 1;
          }
          else {
            stream_write_bits(&s, 1, rem_slots + 1);
            n = size;
            break;
          }
        }
      }
    }
  }

  /* saturated loop: all size coefficients are active */
  while (k > kmin) {
    uint64 x = 0;
    k--;
    for (i = 0; i < size; i++)
      x |= (uint64)((data[i] >> k) & 1u) << i;
    stream_write_bits(&s, x, size);
  }

  *stream = s;
  return (uint)(stream_wtell(&s) - offset);
}

/* compress sequence of size > 64 unsigned integers with no rate constraint */
static uint
_t1(encode_many_ints_prec, UInt)(bitstream* restrict_ stream, uint maxprec, const UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  bitstream_offset offset = stream_wtell(&s);
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint i, k, n, c;

  /* encode one bit plane at a time from MSB to LSB */
  for (k = intprec, n = 0; k-- > kmin;) {
    /* step 1: encode first n bits of bit plane #k */
    for (i = 0; i < n; i++)
      stream_write_bit(&s, (data[i] >> k) & 1u);
    /* step 2: count remaining one-bits in bit plane */
    c = 0;
    for (i = n; i < size; i++)
      c += (data[i] >> k) & 1u;
    /* step 3: unary run-length encode remainder of bit plane */
    for (; n < size && stream_write_bit(&s, !!c); n++)
      for (c--; n < size - 1 && !stream_write_bit(&s, (data[n] >> k) & 1u); n++)
        ;
  }

  *stream = s;
  return (uint)(stream_wtell(&s) - offset);
}

/* compress sequence of size unsigned integers */
static uint
_t1(encode_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, const UInt* restrict_ data, uint size)
{
  /* use fastest available encoder implementation */
  if (with_maxbits(maxbits, maxprec, size)) {
    /* rate constrained path: encode partial bit planes */
    if (size <= 64)
      return _t1(encode_few_ints, UInt)(stream, maxbits, maxprec, data, size); /* 1D, 2D, 3D blocks */
    else
      return _t1(encode_many_ints, UInt)(stream, maxbits, maxprec, data, size); /* 4D blocks */
  }
  else {
    /* variable-rate path: encode whole bit planes */
    if (size <= 64)
      return _t1(encode_few_ints_prec, UInt)(stream, maxprec, data, size); /* 1D, 2D, 3D blocks */
    else
      return _t1(encode_many_ints_prec, UInt)(stream, maxprec, data, size); /* 4D blocks */
  }
}

/* encode block of integers */
static uint
_t2(encode_block, Int, DIMS)(bitstream* stream, uint minbits, uint maxbits, uint maxprec, Int* iblock)
{
  uint bits;
  cache_align_(UInt ublock[BLOCK_SIZE]);
  /* perform decorrelating transform */
  _t2(fwd_xform, Int, DIMS)(iblock);
#if ZFP_ROUNDING_MODE == ZFP_ROUND_FIRST
  /* bias values to achieve proper rounding */
  _t1(fwd_round, Int)(iblock, BLOCK_SIZE, maxprec);
#endif
  /* reorder signed coefficients and convert to unsigned integer */
  _t1(fwd_order, Int)(ublock, iblock, PERM, BLOCK_SIZE);
  /* encode integer coefficients */
  bits = _t1(encode_ints, UInt)(stream, maxbits, maxprec, ublock, BLOCK_SIZE);
  /* write at least minbits bits by padding with zeros */
  if (bits < minbits) {
    stream_pad(stream, minbits - bits);
    bits = minbits;
  }
  return bits;
}
