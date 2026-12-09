//#include "OctBuilder.h"
//
//void OctBuilder::init(const std::vector<Particle>& particles) {
//	std::cout << "NOT IMPLEMENTED: init()\n";
//
//	std::vector<glm::vec4> colors(static_cast<std::size_t>(MaxParticles), glm::vec4(1.0f, 0.85f, 0.2f, 1.0f));
//	createBuffer(buffers.particleBuffers[0], sizeof(Particle) * particles.size(), particles.data());
//	createBuffer(buffers.particleBuffers[1], sizeof(Particle) * particles.size(), particles.data());
//	createBuffer(buffers.mortonBuffer, sizeof(Mcode) * MaxParticles);
//	createBuffer(buffers.inodeBuffer, sizeof(Inode) * MaxParticles);
//	createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * (2 * MaxParticles));
//	createBuffer(buffers.accelerationBuffer, sizeof(glm::vec4) * MaxParticles);
//	createBuffer(buffers.colorBuffer, sizeof(glm::vec4) * colors.size(), colors.data());
//	createBuffer(buffers.aabbBuffer, sizeof(GLuint) * 8);
//	createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * MaxParticles);
//	createBuffer(buffers.scanBuffer, sizeof(GLuint) * MaxParticles);
//
//	glGenVertexArrays(1, &vertexArray);
//	particleInput = 0;
//	bindStorageBuffers(buffers, particleInput);
//
//
//	// Initialize any necessary data structures or buffers here
//}
//
//GLuint OctBuilder::build(GLuint& pbuff) { // Returns obuff, modifies pbuff to sorted array.
//	std::cout << "NOT IMPLEMENTED: build()\n";
//	return 0;
//}
//
//void OctBuilder::buildAABB() {
//	std::cout << "NOT IMPLEMENTED: buildAABB()\n";
//}
//
//void OctBuilder::buildMorton() {
//	std::cout << "NOT IMPLEMENTED: buildMorton()\n";
//}
//
//void OctBuilder::sortMorton() {
//	std::cout << "NOT IMPLEMENTED: sortMorton()\n";
//}
//
//void OctBuilder::mergeParticles() {
//	std::cout << "NOT IMPLEMENTED: mergeParticles()\n";
//}
//
//void OctBuilder::buildRadix() {
//	std::cout << "NOT IMPLEMENTED: buildRadix()\n";
//}
//
//void OctBuilder::scanOffsets() {
//	std::cout << "NOT IMPLEMENTED: scanOffsets()\n";
//}
//
//void OctBuilder::scanMoments() {
//	std::cout << "NOT IMPLEMENTED: scanMoments()\n";
//}
//
//void OctBuilder::buildOctree() {
//	std::cout << "NOT IMPLEMENTED: buildOctree()\n";
//}
//
//void OctBuilder::swapbuffers() {
//	std::cout << "NOT IMPLEMENTED: swapbuffers()\n";
//}
//
