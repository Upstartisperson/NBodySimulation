#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace KarrasReference {

inline constexpr UINT32 NoInternalNode = 0x7fffffffu;

inline int mostSignificantBit(uint64_t value) {
	int bit = -1;
	while (value != 0) {
		value >>= 1;
		++bit;
	}
	return bit;
}

inline int commonPrefix(const std::vector<Mcode>& mcodes, int i, int j) {
	if (j < 0 || j >= static_cast<int>(mcodes.size())) {
		return -1;
	}

	const uint64_t differingBits = mcodes[i].code ^ mcodes[j].code;
	if (differingBits != 0) {
		return 62 - mostSignificantBit(differingBits);
	}

	const uint32_t differingIndices = static_cast<uint32_t>(i) ^ static_cast<uint32_t>(j);
	return 63 + 31 - mostSignificantBit(differingIndices);
}

inline std::vector<Inode> build(const std::vector<Mcode>& mcodes) {
	const int count = static_cast<int>(mcodes.size());
	std::vector<Inode> inodes(count > 1 ? static_cast<std::size_t>(count - 1) : 0);

	for (Inode& inode : inodes) {
		inode.aId = NoInternalNode;
		inode.lId = NoInternalNode;
		inode.rId = NoInternalNode;
		inode.delta = 0;
		inode.mRange[0] = 0;
		inode.mRange[1] = 0;
	}

	for (int i = 0; i < count - 1; ++i) {
		const int leftPrefix = commonPrefix(mcodes, i, i - 1);
		const int rightPrefix = commonPrefix(mcodes, i, i + 1);
		const int direction = rightPrefix > leftPrefix ? 1 : -1;
		const int minPrefix = std::min(leftPrefix, rightPrefix);
		const int maxLength = direction > 0 ? count - 1 - i : i;

		int upper = 2;
		while (upper <= maxLength &&
			   commonPrefix(mcodes, i, i + upper * direction) > minPrefix) {
			upper += std::min(upper, maxLength + 1 - upper);
		}

		int length = 1;
		while (upper - length > 1) {
			const int middle = length + (upper - length) / 2;
			if (commonPrefix(mcodes, i, i + middle * direction) > minPrefix) {
				length = middle;
			} else {
				upper = middle;
			}
		}

		const int end = i + length * direction;
		const int first = std::min(i, end);
		const int last = std::max(i, end);
		const int nodePrefix = commonPrefix(mcodes, first, last);

		int split = first;
		upper = last;
		while (upper - split > 1) {
			const int middle = split + (upper - split) / 2;
			if (commonPrefix(mcodes, first, middle) > nodePrefix) {
				split = middle;
			} else {
				upper = middle;
			}
		}

		Inode& inode = inodes[static_cast<std::size_t>(i)];
		inode.lId = split == first ? NoInternalNode : static_cast<UINT32>(split);
		inode.rId = split + 1 == last ? NoInternalNode : static_cast<UINT32>(split + 1);
		inode.delta = static_cast<UINT32>(std::min(nodePrefix, 63));
		inode.mRange[0] = static_cast<UINT32>(first);
		inode.mRange[1] = static_cast<UINT32>(last);

		if (inode.lId != NoInternalNode) {
			inodes[inode.lId].aId = static_cast<UINT32>(i);
		}
		if (inode.rId != NoInternalNode) {
			inodes[inode.rId].aId = static_cast<UINT32>(i);
		}
	}

	if (!inodes.empty()) {
		inodes[0].aId = NoInternalNode;
	}

	return inodes;
}

inline bool equal(const std::vector<Inode>& actual, const std::vector<Inode>& expected) {
	if (actual.size() != expected.size()) {
		return false;
	}

	for (std::size_t i = 0; i < actual.size(); ++i) {
		const Inode& lhs = actual[i];
		const Inode& rhs = expected[i];
		if (lhs.aId != rhs.aId || lhs.lId != rhs.lId || lhs.rId != rhs.rId ||
			lhs.delta != rhs.delta || lhs.mRange[0] != rhs.mRange[0] ||
			lhs.mRange[1] != rhs.mRange[1]) {
			return false;
		}
	}

	return true;
}

inline bool validate(const std::vector<Inode>& inodes, std::size_t leafCount) {
	if (leafCount < 2) {
		return inodes.empty();
	}
	if (inodes.size() != leafCount - 1 || inodes[0].aId != NoInternalNode) {
		return false;
	}

	for (std::size_t i = 0; i < inodes.size(); ++i) {
		const Inode& inode = inodes[i];
		if (inode.mRange[0] > inode.mRange[1] ||
			inode.mRange[1] >= leafCount || inode.delta > 63) {
			return false;
		}

		for (UINT32 child : { inode.lId, inode.rId }) {
			if (child != NoInternalNode && child >= inodes.size()) {
				return false;
			}
		}
	}

	return true;
}

} // namespace KarrasReference
