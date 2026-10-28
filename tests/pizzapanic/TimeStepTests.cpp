/*
*	The time step: whole 4 ms ticks, the rest carried over; a stall or a clock going back repeats the last step.
*/

#include "framework/Test.h"
#include "pizzapanic/game/TimeStep.h"


using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;


HANATOKA_TEST(TimeStep_Ticks)
{
	TimeStep step;
	HANATOKA_CHECK_EQUAL(step.advance(1000), 0u);		// the clock's first reading
	HANATOKA_CHECK_EQUAL(step.advance(1017), 4u);		// 16 ms stepped, 1 carried
	HANATOKA_CHECK_EQUAL(step.advance(1034), 4u);		// 1 + 17 = 18: 16 stepped, 2 carried
	HANATOKA_CHECK_EQUAL(step.advance(1035), 0u);		// 3 ms: no tick
	HANATOKA_CHECK_EQUAL(step.advance(1036), 1u);
	HANATOKA_CHECK_EQUAL(step.advance(1036 + 128), 32u);	// the most
	HANATOKA_CHECK_EQUAL(step.advance(1164 + 500), 32u);	// a stall: the last step again, the count restarted
	HANATOKA_CHECK_EQUAL(step.advance(1664 + 8), 2u);
	HANATOKA_CHECK_EQUAL(step.advance(1000), 2u);			// the clock back: the same
	HANATOKA_CHECK_EQUAL(step.advance(1001), 0u);
	HANATOKA_CHECK_EQUAL(step.advance(900), 1u);			// after a 0 step, 1
}
