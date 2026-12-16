#pragma once
class TodParticleDefinition;

// Load one validated PTC1 stream. Catalog records borrow their generated ranges until Free.
void TodParticleLoadCompiledDefinition(TodParticleDefinition& definition, const char* path);
void TodParticleFreeCompiledDefinition(TodParticleDefinition& definition);
