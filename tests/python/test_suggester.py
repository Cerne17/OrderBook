import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "python"))

from agents import suggest_orders
from agents.validation import INT64_MAX

CONTEXT = {"round": 4, "ticker": "PETR4", "reference_price_minor": 3000, "last_price_minor": None,
           "tick_size_minor": 5, "best_bid_minor": None, "best_ask_minor": None}


def agent(agent_id=2, bias=5000, lot=10, interval=2, margin=100, cash=100000, shares=50):
    return {"agent_id": agent_id,
            "profile": {"buy_bias_bps": bias, "max_lot": lot, "interval_rounds": interval,
                        "price_margin_bps": margin},
            "cash_free_minor": cash, "shares_free": shares}


class SuggestOrdersTest(unittest.TestCase):
    def test_same_input_same_orders(self):
        agents = [agent(2), agent(4)]
        self.assertEqual(suggest_orders(CONTEXT, agents), suggest_orders(CONTEXT, agents))

    def test_seed_is_optional_and_reproducible(self):
        agents = [agent(i) for i in range(0, 20, 2)]
        self.assertEqual(suggest_orders(CONTEXT, agents, 42), suggest_orders(CONTEXT, agents, 42))
        self.assertEqual(suggest_orders(CONTEXT, agents, None), suggest_orders(CONTEXT, agents))

    def test_seed_changes_orders(self):
        agents = [agent(i, lot=100, cash=10 ** 9, shares=1000) for i in range(0, 40, 2)]
        variants = {tuple(map(str, suggest_orders(CONTEXT, agents, seed))) for seed in range(10)}
        self.assertGreater(len(variants), 1)

    def test_seed_validation(self):
        for bad in ("1", 1.5, True):
            with self.assertRaises(TypeError):
                suggest_orders(CONTEXT, [agent()], bad)
        with self.assertRaises(ValueError):
            suggest_orders(CONTEXT, [agent()], INT64_MAX + 1)
        self.assertEqual(len(suggest_orders(CONTEXT, [agent()], -1)), 1)

    def test_only_agents_acting_this_round(self):
        orders = suggest_orders(CONTEXT, [agent(2), agent(3)])
        self.assertEqual([o["agent_id"] for o in orders], [2])

    def test_bias_extremes_choose_side(self):
        self.assertEqual(suggest_orders(CONTEXT, [agent(bias=10000)])[0]["side"], "BUY")
        self.assertEqual(suggest_orders(CONTEXT, [agent(bias=0)])[0]["side"], "SELL")

    def test_falls_back_to_other_side(self):
        order = suggest_orders(CONTEXT, [agent(bias=10000, cash=0)])[0]
        self.assertEqual(order["side"], "SELL")

    def test_no_order_without_cash_and_shares(self):
        self.assertEqual(suggest_orders(CONTEXT, [agent(cash=0, shares=0)]), [])

    def test_order_respects_limits_and_tick(self):
        for agent_id in range(0, 40, 2):
            order = suggest_orders(CONTEXT, [agent(agent_id, lot=7, cash=20000, shares=3)])[0]
            self.assertEqual(order["price_minor"] % 5, 0)
            self.assertGreaterEqual(order["qty"], 1)
            if order["side"] == "BUY":
                self.assertLessEqual(order["qty"], min(7, 20000 // order["price_minor"]))
            else:
                self.assertLessEqual(order["qty"], 3)

    def test_zero_margin_prices_at_anchor(self):
        order = suggest_orders({**CONTEXT, "last_price_minor": 3100}, [agent(margin=0)])[0]
        self.assertEqual(order["price_minor"], 3100)

    def test_empty_agent_list(self):
        self.assertEqual(suggest_orders(CONTEXT, []), [])

    def test_price_floor_is_one_tick(self):
        ctx = {**CONTEXT, "reference_price_minor": 3, "tick_size_minor": 5}
        order = suggest_orders(ctx, [agent(margin=0)])[0]
        self.assertEqual(order["price_minor"], 5)

    def test_tick_larger_than_anchor(self):
        ctx = {**CONTEXT, "reference_price_minor": 1, "tick_size_minor": 100}
        order = suggest_orders(ctx, [agent(margin=0)])[0]
        self.assertEqual(order["price_minor"], 100)

    def test_rounds_to_nearest_tick_half_up(self):
        for reference, expected in ((3002, 3000), (3003, 3005), (3007, 3005), (3008, 3010)):
            order = suggest_orders({**CONTEXT, "reference_price_minor": reference}, [agent(margin=0)])[0]
            self.assertEqual(order["price_minor"], expected, reference)

    def test_rounds_to_nearest_tick_half_up_even_tick(self):
        for reference, expected in ((3004, 3000), (3005, 3010)):
            ctx = {**CONTEXT, "reference_price_minor": reference, "tick_size_minor": 10}
            self.assertEqual(suggest_orders(ctx, [agent(margin=0)])[0]["price_minor"], expected, reference)

    def test_price_overflow_fails_explicitly(self):
        ctx = {**CONTEXT, "reference_price_minor": INT64_MAX, "tick_size_minor": 10}
        with self.assertRaises(ValueError):
            suggest_orders(ctx, [agent(bias=0, margin=0)])

    def test_cash_below_one_share_falls_back_to_sell(self):
        order = suggest_orders(CONTEXT, [agent(bias=10000, margin=0, cash=2999)])[0]
        self.assertEqual(order["side"], "SELL")

    def test_buy_never_exceeds_cash(self):
        for agent_id in range(0, 60, 2):
            order = suggest_orders(CONTEXT, [agent(agent_id, bias=10000, cash=9000)])[0]
            self.assertLessEqual(order["qty"] * order["price_minor"], 9000)

    def test_negative_agent_id(self):
        orders = suggest_orders(CONTEXT, [agent(-2)])
        self.assertEqual(orders[0]["agent_id"], -2)

    def test_round_zero_rejected(self):
        with self.assertRaises(ValueError):
            suggest_orders({**CONTEXT, "round": 0}, [agent()])

    def test_none_inputs_rejected(self):
        with self.assertRaises(TypeError):
            suggest_orders(CONTEXT, [None])
        with self.assertRaises(TypeError):
            suggest_orders(CONTEXT, [{**agent(), "profile": None}])
        with self.assertRaises(TypeError):
            suggest_orders(None, [agent()])

    def test_invalid_input(self):
        with self.assertRaises(TypeError):
            suggest_orders(CONTEXT, {})
        with self.assertRaises(ValueError):
            suggest_orders(CONTEXT, [agent(2), agent(2)])
        with self.assertRaises(ValueError):
            suggest_orders({**CONTEXT, "tick_size_minor": 0}, [agent()])


if __name__ == "__main__":
    unittest.main()
