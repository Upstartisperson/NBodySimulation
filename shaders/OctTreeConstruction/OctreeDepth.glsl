uint octreeDepth(Inode node) {
    return min(node.delta / 3u, uint(OCTREE_MAX_DEPTH));
}

uint octreeChildDepth(uint childIndex) {
    return childIndex == NO_INTERNAL_NODE
        ? uint(OCTREE_MAX_DEPTH)
        : octreeDepth(inodes[childIndex]);
}
