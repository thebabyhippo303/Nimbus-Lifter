#pragma GCC visibility push(default)
#include <boost/context/detail/fcontext.hpp>
#include <cstddef>
extern "C" {
struct SagasTransfer { void* context; void* data; };
void sagas_context_entry(SagasTransfer);
}
namespace bc=boost::context::detail;
static void enter(bc::transfer_t t) { sagas_context_entry({t.fctx,t.data}); }
extern "C" void* sagas_make_context(void* top,std::size_t bytes) {
 return bc::make_fcontext(top,bytes,enter);
}
extern "C" SagasTransfer sagas_jump_context(void* to) {
 const auto t=bc::jump_fcontext(to,nullptr);return {t.fctx,t.data};
}

#pragma GCC visibility pop
