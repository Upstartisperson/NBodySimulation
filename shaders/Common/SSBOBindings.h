#ifndef SSBO_BINDINGS_H
#define SSBO_BINDINGS_H

#define SSBO_PARTICLE_NUMBER	0
#define SSBO_PARTICLE_INPUT		1
#define SSBO_PARTICLE_OUTPUT	2
#define SSBO_AABB				3
#define SSBO_MORTON_INPUT		4
#define SSBO_MORTON_OUTPUT		5
#define SSBO_INODE				6
#define SSBO_OCTNODE			7
#define SSBO_SCAN_OFFSET		8
#define SSBO_MOMENTS			9
	
//scratch

//scratch Buffer for AABB
#define SSBO_AABB_PARTIAL		10	

//scratch Buffers for Morton Sorting
#define SSBO_RADIX_HIST			10
#define SSBO_RADIX_TILE_OFFSETS 11
#define SSBO_RADIX_TOTALS		12
#define SSBO_RADIX_BASES		13


//#define SSBO_ACCELERATION     5
//
//
//#define SSBO_COLOR            6		//rendering buffer




#endif