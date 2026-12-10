#ifndef SSBO_BINDINGS_H
#define SSBO_BINDINGS_H



//#define SSBO_PARTICLE_NUMBER	0
#define SSBO_BUFFER_SIZE		0
#define SSBO_PARTICLE_INPUT		1
#define SSBO_PARTICLE_OUTPUT	2
#define SSBO_AABB				3
#define SSBO_MORTON_INPUT		4
#define SSBO_MORTON_OUTPUT		5
#define SSBO_INODE				6
#define SSBO_OCTNODE			7
#define SSBO_SCAN_DATA		    8
#define SSBO_MOMENTS			9
	
//Scan TEMP Buffer //Persistant
#define SSBO_SCAN_SCRATCH	    10

//scratch Buffer for AABB
#define SSBO_AABB_PARTIAL		11	

//scratch Buffer 
#define SSBO_LEFT_EDGE_COUNT

//scratch Buffers for Morton Sorting
#define SSBO_RADIX_HIST			11
#define SSBO_RADIX_TILE_OFFSETS 12
#define SSBO_RADIX_TOTALS		13
#define SSBO_RADIX_BASES		14


//#define SSBO_ACCELERATION     5
//
//
//#define SSBO_COLOR            6		//rendering buffer




#endif