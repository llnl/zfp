#if defined(_MSC_VER)
  #include <intrin.h>
#endif

/* true if max compressed size exceeds maxbits */
static int
with_maxbits(uint maxbits, uint maxprec, uint size)
{
  return (maxprec + 1) * size - 1 > maxbits;
}

/* count trailing zeros of non-zero 32-bit unsigned integer */
inline_ uint
zfp_ctz32(uint32 x)
{
#if defined(__GNUC__) || defined(__clang__)
  return (uint)__builtin_ctz((unsigned int)x);
#elif defined(_MSC_VER)
  unsigned long index;
  _BitScanForward(&index, (unsigned long)x);
  return (uint)index;
#else
  uint n = 0;
  if (!(x & 0xffffu)) { n += 16; x >>= 16; }
  if (!(x & 0xffu))   { n += 8;  x >>= 8;  }
  if (!(x & 0xfu))    { n += 4;  x >>= 4;  }
  if (!(x & 0x3u))    { n += 2;  x >>= 2;  }
  if (!(x & 0x1u))    { n += 1;            }
  return n;
#endif
}

/* count trailing zeros of non-zero 64-bit unsigned integer */
inline_ uint
zfp_ctz64(uint64 x)
{
#if defined(__GNUC__) || defined(__clang__)
  return (uint)__builtin_ctzll((unsigned long long)x);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
  unsigned long index;
  _BitScanForward64(&index, (unsigned __int64)x);
  return (uint)index;
#else
  uint n = 0;
  if (!(x & UINT64C(0xffffffff))) { n += 32; x >>= 32; }
  if (!(x & 0xffffu))             { n += 16; x >>= 16; }
  if (!(x & 0xffu))               { n += 8;  x >>= 8;  }
  if (!(x & 0xfu))                { n += 4;  x >>= 4;  }
  if (!(x & 0x3u))                { n += 2;  x >>= 2;  }
  if (!(x & 0x1u))                { n += 1;            }
  return n;
#endif
}

/* count trailing zeros of non-zero UInt */
inline_ uint
_t1(zfp_ctz, UInt)(UInt x)
{
  return sizeof(UInt) == 4 ? zfp_ctz32((uint32)x) : zfp_ctz64((uint64)x);
}
