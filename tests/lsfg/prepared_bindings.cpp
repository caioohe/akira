#include "prepared_bindings.hpp"
#include <cassert>
#include <iostream>
using namespace lsfg;
static void same(const backend::DispatchBinding& a,const backend::DispatchBinding& b){
 assert(a.pass==b.pass&&a.variant==b.variant&&a.groups_x==b.groups_x&&a.groups_y==b.groups_y);
 assert(a.texture_count==b.texture_count&&a.storage_count==b.storage_count);
 assert(a.uniform_slot==b.uniform_slot&&a.uniform_buffer==b.uniform_buffer);
 for(unsigned i=0;i<backend::max_texture_slots;++i){auto x=a.textures[i],y=b.textures[i];assert(x.slot==y.slot&&x.image==y.image&&x.descriptor==y.descriptor&&x.sampler==y.sampler);}
 for(unsigned i=0;i<backend::max_storage_slots;++i){auto x=a.storages[i],y=b.storages[i];assert(x.slot==y.slot&&x.image==y.image&&x.descriptor==y.descriptor);}
}
int main(){
 akira::lsfg_runtime::PreparedBindings prepared;
 for(bool perf:{true,false})for(unsigned flow:{2u,4u}){
  cache::Loaded c;graph::Config config;config.performance=perf;config.generated_frames=1;config.flow_denominator=flow;
  assert(succeeded(graph::build(config,c.graph)));backend::Schedule schedule;assert(succeeded(backend::schedule(c.graph,schedule)));
  backend::Plan plan;plan.uniform_buffers=c.graph.uniform_buffer_count;
  backend::DescriptorLayout layout;assert(succeeded(backend::describe(c.graph,layout)));
  // Construct shader interfaces matching the real graph. No DLL or GPU is needed.
  for(unsigned i=0;i<c.graph.dispatches.size();++i){
   auto& v=c.graph.variants[c.graph.dispatches[i].variant_first];cache::LoadedPass p{};
   p.entry.image_count=v.texture_count;p.entry.storage_image_count=v.storage_count;p.entry.sampler_count=v.sampler_count;
   p.entry.texture_slot_count=v.texture_count;p.entry.uniform_buffer_count=v.uniform_buffer==graph::no_uniform_buffer?0:1;
   for(unsigned j=0;j<v.texture_count;++j)p.slots.push_back({uint8_t(cache::SlotKind::texture),uint8_t(j),uint8_t(j),(j%2 && v.sampler_count)?uint8_t(0):cache::introduced_sampler});
   for(unsigned j=0;j<v.storage_count;++j)p.slots.push_back({uint8_t(cache::SlotKind::storage_image),uint8_t(j),uint8_t(j),0});
   if(p.entry.uniform_buffer_count)p.slots.push_back({uint8_t(cache::SlotKind::uniform_buffer),0,0,0});
   p.entry.slot_count=p.slots.size();c.passes.push_back(p);plan.dispatches.push_back({i,160,90});
  }
  assert(succeeded(prepared.prepare(c,plan,layout,schedule.cycle)));
  // Simulate two warmup frames and intermittent skipped midpoints.
  // Every subsequent read must see the same last writer as a full run.
  std::vector<unsigned> full(layout.images.size()), reduced(full);
  unsigned skipped=0;
  for(unsigned frame=0;frame<schedule.cycle*4;++frame){
   bool skip=frame<schedule.warmup_frames || frame%5==3;
   for(unsigned i=0;i<c.graph.dispatches.size();++i){
    const auto& b=prepared.at(frame%schedule.cycle,i);
    bool execute=!skip || c.graph.dispatches[i].stage==graph::prepass_stage;
    if(!execute) ++skipped;
    if(execute) for(unsigned j=0;j<b.texture_count;++j){
     auto image=b.textures[j].image;
     assert(full[image]==reduced[image]);
    }
    for(unsigned j=0;j<b.storage_count;++j){
     auto image=b.storages[j].image;
     full[image]=1+frame*c.graph.dispatches.size()+i;
     if(execute) reduced[image]=full[image];
    }
   }
  }
  assert(skipped>0);
  std::cout<<"skipped="<<skipped<<" ";
  unsigned barriers=0, invalidations=0;
  for(unsigned phase=0;phase<schedule.cycle*3;++phase){
   std::vector<uint8_t> hazards(layout.images.size());
   for(unsigned i=0;i<c.graph.dispatches.size();++i){
    backend::DispatchBinding direct;assert(succeeded(backend::bind(c,plan,layout,i,phase,direct)));
    same(direct,prepared.at(phase%schedule.cycle,i));
    bool barrier=false, invalidate=false;
    for(unsigned j=0;j<direct.texture_count;++j)
      if(hazards[direct.textures[j].image]&2){barrier=true;invalidate=true;}
    for(unsigned j=0;j<direct.storage_count;++j)
      if(hazards[direct.storages[j].image])barrier=true;
    if(barrier){++barriers;std::fill(hazards.begin(),hazards.end(),0);}
    if(invalidate)++invalidations;
    unsigned nt=0,ns=0;
    for(unsigned j=0;j<direct.texture_count;++j){auto t=direct.textures[j]; nt=std::max(nt,unsigned(t.slot)+1);hazards[t.image]|=1;}
    for(unsigned j=0;j<direct.storage_count;++j){auto t=direct.storages[j]; ns=std::max(ns,unsigned(t.slot)+1);hazards[t.image]|=2;}
    const auto& m=prepared.metadata(phase%schedule.cycle,i);
    assert(m.barrier==barrier&&m.invalidateImages==invalidate&&m.textureSlots==nt&&m.storageSlots==ns);
   }
  }
  assert(barriers>0&&invalidations>0);
  std::cout<<(perf?"performance":"quality")<<" flow=1/"<<flow<<" equivalent records="<<prepared.size()<<" barriers="<<barriers<<" invalidations="<<invalidations<<'\n';
  auto broken=c;broken.passes.back().entry.slot_count++;
  assert(!succeeded(prepared.prepare(broken,plan,layout,schedule.cycle)));assert(prepared.size()==0);
  assert(!succeeded(prepared.prepare(c,plan,layout,0)));assert(!succeeded(prepared.prepare(c,plan,layout,65)));
 }
}
