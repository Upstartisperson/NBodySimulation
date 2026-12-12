#ifndef BUFFERS_GLSL
#define BUFFERS_GLSL

#ifndef SCAN_TYPE_GLSL
#define SCAN_TYPE_GLSL

#ifdef SCAN_VEC4

    #define SCAN_TYPE vec4
    #define SCAN_ZERO vec4(0.0)

#else

    #define SCAN_TYPE uint
    #define SCAN_ZERO 0u

#endif

#endif


// #ifdef USE_BUFFER_SIZE
// layout(std430, binding = SSBO_PARTICLE_NUMBER)
// buffer ParticleNumberBuffer { uint pnum; };
// //uniform uint pnum = pnumBuffer[0];
// #endif

#ifdef USE_BUFFER_SIZE
layout(std430, binding = SSBO_BUFFER_SIZE)
buffer BufferSizeBuffer { vec4 bounds[2]; uint pnum; uint onum; };
#endif



// Particle buffers
#ifdef USE_PARTICLE_INPUT
layout(std430, binding = SSBO_PARTICLE_INPUT)
buffer ParticleInputBuffer { Particle pbuffI[]; };
#endif

#ifdef USE_PARTICLE_OUTPUT
layout(std430, binding = SSBO_PARTICLE_OUTPUT)
buffer ParticleOutputBuffer { Particle pbuffO[];};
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

// Radix Sort
#ifdef USE_MORTON_SCRATCH
layout(std430, binding = SSBO_RADIX_HIST)
buffer RadixHistogramBuffer { uint radixHist[]; };

layout(std430, binding = SSBO_RADIX_TILE_OFFSETS)
buffer RadixTileOffsetBuffer { uint radixTileOffsets[]; };

layout(std430, binding = SSBO_RADIX_TOTALS)
buffer RadixTotalsBuffer { uint radixDigitTotals[]; };

layout(std430, binding = SSBO_RADIX_BASES)
buffer RadixBasesBuffer { uint radixDigitBases[]; };
#endif

//Scan
// Generic in-place scan data
#ifdef USE_SCAN_DATA
layout(std430, binding = SSBO_SCAN_DATA)
buffer GenericScanDataBuffer { SCAN_TYPE scanData[]; };
#endif

// Generic scan scratch storage
#ifdef USE_SCAN_SCRATCH
layout(std430, binding = SSBO_SCAN_SCRATCH)
buffer GenericScanScratchBuffer { SCAN_TYPE scanScratch[]; };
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

#ifdef USE_OCT_CHILD_OFFSETS
layout(std430, binding = SSBO_OCT_CHILD_OFFSETS)
buffer OctChildOffsetBuffer { uint octChildOffsets[]; };
#endif

#ifdef USE_OCT_CHILDREN
layout(std430, binding = SSBO_OCT_CHILDREN)
buffer OctChildIndexBuffer { uint octChildIndices[]; };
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


#endif
