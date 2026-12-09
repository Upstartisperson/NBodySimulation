#ifndef BUFFERS_GLSL
#define BUFFERS_GLSL

#ifdef USE_PARTICLE_NUMBER
layout(std430, binding = SSBO_PARTICLE_NUMBER)
buffer ParticleNumberBuffer { uint pnum; };
//uniform uint pnum = pnumBuffer[0];
#endif

// Particle buffers
#ifdef USE_PARTICLE_INPUT
layout(std430, binding = SSBO_PARTICLE_INPUT)
buffer ParticleInputBuffer { Particle pbuffI[]; };
#endif

#ifdef USE_PARTICLE_OUTPUT
layout(std430, binding = SSBO_PARTICLE_OUTPUT)
buffer ParticleOutputBuffer { Particle pBbuffO[];};
#endif

// AABB
#ifdef USE_AABB
layout(std430, binding = SSBO_AABB)
buffer AABBBuffer { vec4 bounds[2]; };
#endif

// Morton codes
#ifdef USE_MORTON_INPUT
layout(std430, binding = SSBO_MORTON_INPUT)
buffer MortonBufferInput { Mcode mcodes[];};
#endif

#ifdef USE_MORTON_OUTPUT
layout(std430, binding = SSBO_MORTON_OUTPUT)
buffer MortonBufferOutput { Mcode mcodes_out[];};
#endif

#ifdef USE_MORTON_SCRATCH
layout(std430, binding = SSBO_RADIX_HIST)
buffer RadixHistogramBuffer { uint radixHist[]; };

layout(std430, binding = SSBO_RADIX_TILE_OFFSETS)
buffer RadixTileOffsetBuffer { uint radixTileOffsets[]; };

layout(std430, binding = SSBO_RADIX_TOTALS)
buffer RadixTotalsBuffer {
    uint radixDigitTotals[];
};

layout(std430, binding = SSBO_RADIX_BASES)
buffer RadixBasesBuffer { uint radixDigitBases[]; };
#endif

// Binary radix tree
#ifdef USE_INODE
layout(std430, binding = SSBO_INODE)
buffer InodeBuffer { Inode inodes[]; };
#endif


// Octree
#ifdef USE_OCTNODE
layout(std430, binding = SSBO_OCTNODE)
buffer OctnodeBuffer { Octnode onodes[]; };
#endif

// Particle acceleration
#ifdef USE_ACCELERATION
layout(std430, binding = SSBO_ACCELERATION)
buffer AccelerationBuffer { vec4 accBuff[]; };
#endif

// Particle colors
#ifdef USE_COLOR
layout(std430, binding = SSBO_COLOR)
buffer ColorBuffer { vec4 colBuff[]; };
#endif





#ifdef USE_AABB_PARTIAL
layout(std430, binding = SSBO_AABB_PARTIAL)
buffer AABBPartialBuffer { vec4 pbounds[]; };
#endif

// First moment of mass
#ifdef USE_MOMENTS
layout(std430, binding = SSBO_MOMENTS)
buffer MomentBuffer { vec4 m1Buff[]; };
#endif

// Prefix scans
#ifdef USE_SCAN
layout(std430, binding = SSBO_SCAN)
buffer ScanBuffer { uint scanBuff[]; };
#endif

#endif