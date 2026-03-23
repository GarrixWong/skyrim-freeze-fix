
namespace Hooks
{
	class LockHook
	{
	public:
		static void Hook()
		{
			auto address = REL::VariantID(40287, 41296, 0x6fae90).address();
			auto lockOffset = REL::VariantOffset(0x39C, AE_CHECK(SKSE::RUNTIME_SSE_1_6_629, 0x39D, 0x3AB), 0x39C).offset();
			auto unlockOffset = REL::VariantOffset(0x415, AE_CHECK(SKSE::RUNTIME_SSE_1_6_629, 0x416, 0x424), 0x415).offset();
			_lockObj = reinterpret_cast<decltype(_lockObj)>(REL::VariantID(517924, 404440, 0x3000B78).address());

			_lockForWrite = REL::VariantID(66977, 68234, 0xc421d0);
			_unlockForWrite = REL::VariantID(66983, 68240, 0xc42420);

			SKSE::GetTrampoline().write_call<5>(address + lockOffset,
				processLock);
			SKSE::GetTrampoline().write_call<5>(address + unlockOffset,
				processUnLock);

			logs::info("LockHook Installed");
		}

	private:
		static void processLock(RE::BSReadWriteLock* obj) {
			_lockObj->Lock();
			_lockForWrite(obj);
		}

		static void processUnLock(RE::BSReadWriteLock* obj) {
			_lockObj->Unlock();
			_unlockForWrite(obj);
		}

		static inline RE::BSSpinLock* _lockObj = nullptr;

		static inline REL::Relocation<decltype(&RE::BSReadWriteLock::LockForWrite)> _lockForWrite;
		static inline REL::Relocation<decltype(&RE::BSReadWriteLock::UnlockForWrite)> _unlockForWrite;
	};

	// ============================================================================
	// PathingDeadlockFix
	//
	// Fixes a deadlock in the pathing system's notification queue drain function
	// (FUN_1410e3160 at SE offset 0x10e3160).
	//
	// Root Cause:
	//   The original function acquires a mutex (pathingManager+0x8), then iterates
	//   the notification queue. When an object's refcount drops to zero, it calls
	//   the virtual destructor WHILE STILL HOLDING THE MUTEX. The destructor chain
	//   (PathingTaskData::~dtor -> BSWin32TaskletData::~dtor) contains a CAS
	//   spinlock wait at obj+0x1C that blocks until a worker thread finishes
	//   executing the task. But that worker thread needs the SAME mutex to enqueue
	//   its result, creating a circular deadlock.
	//
	// Fix Strategy:
	//   "Collect-then-release-then-destroy" pattern. We hook all call sites to
	//   the buggy function and redirect to our fixed version that:
	//     Phase 1 (under lock): Collect objects whose refcount reaches zero into
	//                           a temporary list instead of destroying them.
	//     Phase 2 (lock released): Destroy the collected objects safely.
	// ============================================================================
	class PathingDeadlockFix
	{
	public:
		static void Hook()
		{
			// The buggy function FUN_1410e3160 is at SE offset 0x10e3160.
			// It is called from 4 functions. We hook each call site.
			//
			// Call sites (SE):
			//   0x1410e1f2d  in FUN_1410e1dd0 (offset 0x10e1dd0)
			//   0x1410e22ee  in FUN_1410e2110 (offset 0x10e2110) - Pathing System Update
			//   0x1410e2ade  in FUN_1410e2a80 (offset 0x10e2a80)
			//   0x1410e2e0a  in FUN_1410e2db0 (offset 0x10e2db0)

			auto& trampoline = SKSE::GetTrampoline();

			// All call sites use a 5-byte E8 (CALL rel32) instruction.
			// write_call<5> replaces the call target and returns the original.
			// We don't need the original since we're reimplementing the function.

			constexpr std::uintptr_t callSite1 = 0x10e1f2d;  // in FUN_1410e1dd0
			constexpr std::uintptr_t callSite2 = 0x10e22ee;  // in FUN_1410e2110
			constexpr std::uintptr_t callSite3 = 0x10e2ade;  // in FUN_1410e2a80
			constexpr std::uintptr_t callSite4 = 0x10e2e0a;  // in FUN_1410e2db0

			auto base = REL::Module::get().base();

			trampoline.write_call<5>(base + callSite1, NotificationQueueDrain_Fixed);
			trampoline.write_call<5>(base + callSite2, NotificationQueueDrain_Fixed);
			trampoline.write_call<5>(base + callSite3, NotificationQueueDrain_Fixed);
			trampoline.write_call<5>(base + callSite4, NotificationQueueDrain_Fixed);

			// Cache the addresses of engine functions we need to call
			_MutexLock = REL::Offset(0x132BD0).address();
			_MutexRW_EnterWriteLock = REL::Offset(0xC07350).address();
			_BSReadWriteLock_UnlockWrite = REL::Offset(0xC075A0).address();  // NOT 0xC07590 (that's ExitReadLock!)
			_FUN_1410e4c00 = REL::Offset(0x10e4c00).address();
			_FUN_1410e4c20 = REL::Offset(0x10e4c20).address();
			_FUN_1410e3e40 = REL::Offset(0x10e3e40).address();
			_FUN_1410e3350 = REL::Offset(0x10e3350).address();
			_BSTArrayAllocatorFunctor_sub = REL::Offset(0xC06570).address();

			logs::info("PathingDeadlockFix Installed - hooked 4 call sites");
		}

	private:
		// ====================================================================
		// Mutex helper types matching engine layout
		// ====================================================================
		struct EngineMutex
		{
			volatile std::uint32_t threadId;  // +0x0
			volatile std::uint32_t lockCount; // +0x4
		};

		// ====================================================================
		// Engine function typedefs
		// ====================================================================
		using MutexLock_t = void (*)(void* mutex, std::uint32_t spinCount);
		using MutexRW_EnterWriteLock_t = void (*)(void* mutexRW);
		using BSReadWriteLock_UnlockWrite_t = void (*)(void* lock);
		using FUN_1410e4c00_t = void (*)(void* arrayPtr, std::uint64_t* outEnd);
		using FUN_1410e4c20_t = void (*)(void* arrayPtr, std::int64_t* outBegin);
		using FUN_1410e3e40_t = void (*)(void* destArray, void* srcEntry);
		using FUN_1410e3350_t = void (*)(void* dest, std::int64_t param2, std::uint32_t param3, void* param4);
		using BSTArrayAllocatorFunctor_sub_t = void (*)(void* outResult, void* inputPtr);

		// ====================================================================
		// Cached function pointers
		// ====================================================================
		static inline std::uintptr_t _MutexLock = 0;
		static inline std::uintptr_t _MutexRW_EnterWriteLock = 0;
		static inline std::uintptr_t _BSReadWriteLock_UnlockWrite = 0;
		static inline std::uintptr_t _FUN_1410e4c00 = 0;
		static inline std::uintptr_t _FUN_1410e4c20 = 0;
		static inline std::uintptr_t _FUN_1410e3e40 = 0;
		static inline std::uintptr_t _FUN_1410e3350 = 0;
		static inline std::uintptr_t _BSTArrayAllocatorFunctor_sub = 0;

		// ====================================================================
		// Inline mutex unlock (matches engine's unlock pattern)
		// ====================================================================
		static void MutexUnlock(void* mutexPtr)
		{
			auto* mtx = reinterpret_cast<EngineMutex*>(mutexPtr);
			if (!mutexPtr)
				return;

			_mm_lfence();
			if (mtx->threadId == REX::W32::GetCurrentThreadId()) {
				if (mtx->lockCount == 1) {
					mtx->threadId = 0;
					_mm_mfence();
					_InterlockedCompareExchange(
						reinterpret_cast<volatile long*>(&mtx->lockCount), 0, 1);
				} else {
					_InterlockedDecrement(
						reinterpret_cast<volatile long*>(&mtx->lockCount));
				}
			}
		}

		// ====================================================================
		// Fixed notification queue drain function
		//
		// This replaces FUN_1410e3160. The key change is that object destructors
		// (virtual calls through vtable[0]) are deferred until AFTER the mutex
		// at pathingManager+0x8 is released, preventing the deadlock.
		// ====================================================================
		static void NotificationQueueDrain_Fixed(std::int64_t pathingManager)
		{
			// Temporary list for objects that need destruction after lock release
			// Using a small inline buffer to avoid heap allocation in common case
			struct DestroyEntry {
				std::int64_t obj;
			};
			static constexpr std::size_t kInlineCapacity = 64;
			DestroyEntry inlineBuffer[kInlineCapacity];
			std::size_t destroyCount = 0;

			// We may need to dynamically allocate if there are more entries
			std::vector<DestroyEntry> overflowBuffer;

			auto addToDestroyList = [&](std::int64_t obj) {
				if (destroyCount < kInlineCapacity) {
					inlineBuffer[destroyCount++] = { obj };
				} else {
					overflowBuffer.push_back({ obj });
				}
			};

			// ================================================================
			// Phase 1: Acquire mutex and collect objects (same as original,
			//          but destructors are deferred)
			// ================================================================

			void* mutex = reinterpret_cast<void*>(pathingManager + 8);

			// Lock the notification queue mutex (Mutex::Lock1 with spin_count=0)
			reinterpret_cast<MutexLock_t>(_MutexLock)(mutex, 0);

			// --- Process pending destroy queue (pathingManager + 4296) ---
			// Original: *(mgr + 0x10C8) = entries array pointer
			//           *(mgr + 0x10D8) = entry count
			auto* destroyQueueEntries = *reinterpret_cast<std::int64_t**>(pathingManager + 4296);
			if (destroyQueueEntries) {
				std::uint32_t count = *reinterpret_cast<std::uint32_t*>(pathingManager + 4312);
				if (count) {
					for (std::uint32_t i = 0; i < count; ++i) {
						std::int64_t obj = destroyQueueEntries[i];
						if (obj) {
							// Atomically decrement refcount at obj+0x28
							long oldRef = _InterlockedExchangeAdd(
								reinterpret_cast<volatile long*>(obj + 40), -1);
							if (oldRef == 1) {
								// Refcount reached zero - DEFER destruction
								// Original code called vtable[0](obj, 1) here = BUG
								addToDestroyList(obj);
							}
						}
					}
				}
				// Clear the count
				*reinterpret_cast<std::uint32_t*>(pathingManager + 4312) = 0;
			}

			// --- Process result queue and collect entries to destroy ---
			// pathingManager + 0x10 = result queue data pointer
			// pathingManager + 0x20 = result queue count
			// Each result entry is 16 bytes: [4-byte status, 4-byte pad, 8-byte obj_ptr]
			// For entries with status <= 1 and non-null obj_ptr, move them to destroy queue
			std::uint32_t resultCount = *reinterpret_cast<std::uint32_t*>(pathingManager + 32);
			for (std::uint32_t i = 0; i < resultCount; ++i) {
				std::int64_t entryAddr = *reinterpret_cast<std::int64_t*>(pathingManager + 16)
					+ static_cast<std::int64_t>(16) * i;
				std::uint32_t status = *reinterpret_cast<std::uint32_t*>(entryAddr);
				std::int64_t objPtr = *reinterpret_cast<std::int64_t*>(entryAddr + 8);
				if (status <= 1 && objPtr) {
					// FUN_1410e3e40: append entry to the pending destroy queue
					reinterpret_cast<FUN_1410e3e40_t>(_FUN_1410e3e40)(
						reinterpret_cast<void*>(pathingManager + 4296),
						reinterpret_cast<void*>(entryAddr + 8));
				}
			}

			// --- Decrement refcounts on result queue entries and collect ---
			std::int64_t resultQueueData = *reinterpret_cast<std::int64_t*>(pathingManager + 16);
			if (resultQueueData) {
				std::uint32_t count2 = *reinterpret_cast<std::uint32_t*>(pathingManager + 32);
				if (count2) {
					// Result entries are 16 bytes each; obj pointer at offset +8
					auto* objSlot = reinterpret_cast<std::int64_t*>(resultQueueData + 8);
					for (std::uint32_t i = 0; i < count2; ++i) {
						std::int64_t obj = *objSlot;
						if (obj) {
							long oldRef = _InterlockedExchangeAdd(
								reinterpret_cast<volatile long*>(obj + 40), -1);
							if (oldRef == 1) {
								// DEFER destruction instead of immediate vtable call
								addToDestroyList(obj);
							}
						}
						objSlot += 2;  // advance 16 bytes (2 * sizeof(int64_t))
					}
				}
				// Clear result count
				*reinterpret_cast<std::uint32_t*>(pathingManager + 32) = 0;
			}

			// ================================================================
			// Phase 2: Release the notification queue mutex
			// ================================================================
			MutexUnlock(mutex);

			// ================================================================
			// Phase 3: Destroy collected objects OUTSIDE the lock
			//          This is the key fix - SleepEx in the destructor chain
			//          can no longer block while we hold the mutex.
			// ================================================================
			for (std::size_t i = 0; i < destroyCount; ++i) {
				std::int64_t obj = inlineBuffer[i].obj;
				// Call virtual destructor: obj->vtable[0](obj, 1)
				auto vtable = *reinterpret_cast<void***>(obj);
				reinterpret_cast<void (*)(std::int64_t, std::int64_t)>(vtable[0])(obj, 1);
			}
			for (auto& entry : overflowBuffer) {
				auto vtable = *reinterpret_cast<void***>(entry.obj);
				reinterpret_cast<void (*)(std::int64_t, std::int64_t)>(vtable[0])(entry.obj, 1);
			}

			// ================================================================
			// Phase 4: The remainder of the original function
			//          (MutexRW section for processing the task list)
			// ================================================================

			// MutexRW::EnterWriteLock(pathingManager + 4240)
			reinterpret_cast<MutexRW_EnterWriteLock_t>(_MutexRW_EnterWriteLock)(
				reinterpret_cast<void*>(pathingManager + 4240));

			// Iterate the pending destroy queue under the RW lock
			// FUN_1410e4c00(pathingManager + 4296, &endIter)
			// FUN_1410e4c20(pathingManager + 4296, &beginIter)
			std::uint64_t endIter = 0;
			std::int64_t beginIter = 0;

			reinterpret_cast<FUN_1410e4c00_t>(_FUN_1410e4c00)(
				reinterpret_cast<void*>(pathingManager + 4296), &endIter);
			reinterpret_cast<FUN_1410e4c20_t>(_FUN_1410e4c20)(
				reinterpret_cast<void*>(pathingManager + 4296), &beginIter);

			for (std::uint64_t iter = endIter; iter != static_cast<std::uint64_t>(beginIter); iter += 8) {
				// Read the object pointer and get field at +0x30
				std::int64_t iterObj = *reinterpret_cast<std::int64_t*>(iter);
				std::int64_t fieldVal = *reinterpret_cast<std::int64_t*>(iterObj + 0x30);

				// BSTArrayAllocatorFunctor<>:: sub_140C06570(&outResult, fieldVal)
				std::uint32_t outResult = 0;
				reinterpret_cast<BSTArrayAllocatorFunctor_sub_t>(_BSTArrayAllocatorFunctor_sub)(
					&outResult, reinterpret_cast<void*>(fieldVal));

				// FUN_1410e3350(pathingManager + 4256, *(pathingManager + 4288), outResult, &fieldVal)
				reinterpret_cast<FUN_1410e3350_t>(_FUN_1410e3350)(
					reinterpret_cast<void*>(pathingManager + 4256),
					*reinterpret_cast<std::int64_t*>(pathingManager + 4288),
					outResult,
					&fieldVal);
			}

			// BSReadWriteLock::UnlockWrite(pathingManager + 4240)
			if (pathingManager != -4240) {
				reinterpret_cast<BSReadWriteLock_UnlockWrite_t>(_BSReadWriteLock_UnlockWrite)(
					reinterpret_cast<void*>(pathingManager + 4240));
			}
		}
	};
}

void InitializeMessaging()
{
	if (!SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
		switch (message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Hooks::LockHook::Hook();
			Hooks::PathingDeadlockFix::Hook();
			break;
		default:
			break;
		}
		})) {
		SKSE::stl::report_and_fail("Unable to register message listener.");
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);

	auto& trampoline = SKSE::GetTrampoline();
	// Increased trampoline size: 28 bytes for LockHook + 4*14 bytes for PathingDeadlockFix
	// Each write_call<5> needs ~14 bytes in the trampoline (JMP stub)
	trampoline.create(128);
	logs::info("Trampoline initialized");

	InitializeMessaging();

	return true;
}
