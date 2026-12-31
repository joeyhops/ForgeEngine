#include "InputBuffer.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("InputBuffer keeps a press for its window and hands it out once",
          "[unit][input]") {
  InputBuffer b;
  CHECK_FALSE(b.consume(InputAction::Dodge));

  b.record(InputAction::Dodge);
  b.tick(InputBuffer::k_window * 0.5f);
  CHECK(b.peek(InputAction::Dodge));
  CHECK_FALSE(b.peek(InputAction::AttackLight));
  CHECK(b.consume(InputAction::Dodge));
  CHECK_FALSE(b.consume(InputAction::Dodge));

  b.record(InputAction::Dodge);
  b.tick(InputBuffer::k_window);
  CHECK_FALSE(b.peek(InputAction::Dodge));

  b.record(InputAction::Dodge);
  b.clear();
  CHECK_FALSE(b.peek(InputAction::Dodge));
}
