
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

			logs::info("Hook Installed");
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
}

void InitializeMessaging()
{
	if (!SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
		switch (message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Hooks::LockHook::Hook();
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
	trampoline.create(28);
	logs::info("Trampoline initialized");

	InitializeMessaging();

	return true;
}
