import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "python"))

from agents.validation import INT64_MAX
from agents import ParticipantResult, PortfolioView, Report, ReportCalculator, TradeRecord, compute_report

TRADE = {"qty": 10, "price_minor": 1000, "trade_id": 1}
PORT = {"participant_id": 1, "cash_total_minor": 5000, "shares_total": 10, "initial_equity_minor": 15000}


class ReportTest(unittest.TestCase):
    def test_notional(self):
        self.assertEqual(TradeRecord.parse_list([TRADE])[0].notional, 10000)

    def test_equity_at(self):
        self.assertEqual(PortfolioView.parse_list([PORT])[0].equity_at(1100), 16000)

    def test_report_to_dict(self):
        report = Report(10, 1000, (ParticipantResult(1, 16000, 1000),))
        self.assertEqual(report.to_dict(), {
            "total_qty": 10,
            "last_price_minor": 1000,
            "results": [{"participant_id": 1, "equity_minor": 16000, "pnl_minor": 1000}],
        })

    def test_duplicate_ids(self):
        with self.assertRaises(ValueError):
            TradeRecord.parse_list([TRADE, TRADE])
        with self.assertRaises(ValueError):
            PortfolioView.parse_list([PORT, PORT])

    def test_calculator(self):
        report = ReportCalculator.build(TradeRecord.parse_list([TRADE]), PortfolioView.parse_list([PORT]))
        self.assertEqual(report.results[0].equity_minor, 15000)
        self.assertEqual(report.results[0].pnl_minor, 0)

    def test_calculator_without_trades(self):
        with self.assertRaises(ValueError):
            ReportCalculator.build([], PortfolioView.parse_list([PORT]))

    def test_last_price_is_highest_trade_id(self):
        later = {"qty": 5, "price_minor": 1200, "trade_id": 3}
        earlier = {"qty": 2, "price_minor": 900, "trade_id": 2}
        report = compute_report([later, TRADE, earlier], [PORT])
        self.assertEqual(report["last_price_minor"], 1200)
        self.assertEqual(report["total_qty"], 17)
        self.assertEqual(report["results"][0]["pnl_minor"], 2000)

    def test_compute_report_rejects_bad_input(self):
        with self.assertRaises(TypeError):
            compute_report({}, [PORT])
        with self.assertRaises(TypeError):
            compute_report([{**TRADE, "qty": True}], [PORT])
        with self.assertRaises(ValueError):
            compute_report([TRADE], [{**PORT, "shares_total": -1}])
        with self.assertRaises(ValueError):
            compute_report([{"qty": 1, "price_minor": 1}], [PORT])

    def test_empty_portfolios(self):
        self.assertEqual(compute_report([TRADE], [])["results"], [])

    def test_empty_trades(self):
        with self.assertRaises(ValueError):
            compute_report([], [PORT])

    def test_trade_id_zero_rejected(self):
        with self.assertRaises(ValueError):
            compute_report([{**TRADE, "trade_id": 0}], [PORT])

    def test_results_follow_portfolio_order(self):
        ports = [{**PORT, "participant_id": pid} for pid in (7, 3, 5)]
        ids = [r["participant_id"] for r in compute_report([TRADE], ports)["results"]]
        self.assertEqual(ids, [7, 3, 5])

    def test_negative_pnl(self):
        port = {**PORT, "initial_equity_minor": 20000}
        self.assertEqual(compute_report([TRADE], [port])["results"][0]["pnl_minor"], -5000)

    def test_empty_wallet(self):
        port = {**PORT, "cash_total_minor": 0, "shares_total": 0}
        result = compute_report([TRADE], [port])["results"][0]
        self.assertEqual((result["equity_minor"], result["pnl_minor"]), (0, -15000))

    def test_non_list_arguments(self):
        with self.assertRaises(TypeError):
            compute_report([TRADE], None)

    def test_equity_overflow_fails_explicitly(self):
        port = {**PORT, "shares_total": INT64_MAX}
        with self.assertRaises(ValueError):
            compute_report([TRADE], [port])

    def test_pnl_at_int64_edges_does_not_overflow(self):
        # equity e capital inicial são não negativos e cabem em int64, logo a diferença também cabe.
        port = {**PORT, "cash_total_minor": 0, "shares_total": 0, "initial_equity_minor": INT64_MAX}
        self.assertEqual(compute_report([TRADE], [port])["results"][0]["pnl_minor"], -INT64_MAX)
        port = {**PORT, "cash_total_minor": INT64_MAX, "shares_total": 0, "initial_equity_minor": 0}
        self.assertEqual(compute_report([TRADE], [port])["results"][0]["pnl_minor"], INT64_MAX)

    def test_total_qty_overflow_fails_explicitly(self):
        trades = [{**TRADE, "qty": INT64_MAX, "trade_id": 1}, {**TRADE, "qty": 1, "trade_id": 2}]
        with self.assertRaises(ValueError):
            compute_report(trades, [])


if __name__ == "__main__":
    unittest.main()
