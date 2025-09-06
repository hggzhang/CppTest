#include "EventTestHeader.h"
#include "EventBus.h"

void event_test_main()
{
	auto lmd1 = [](const EventPosition& e) {
		LOG_VAR(e.X);
		LOG_VAR(e.Y);
	};

	auto register1 = std::make_shared<EventRegister>();
	int id1 = register1->Sub<EventPosition>(lmd1);
	EventBus::GetInst().Pub(EventPosition(10, 20));
	register1->UnSub(id1);
	EventBus::GetInst().Pub(EventPosition(20, 20));
} 