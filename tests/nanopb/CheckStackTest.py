#!/usr/bin/env python3
"""Behavior checks for compiler-estimated polynomial stack-chain budgets."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name('check_stack.py')


class PolynomialStackBudgetTest(unittest.TestCase):
    def check(self, polynomial=1488, include_phases=True, wrapper=32):
        entries = [
            ('Piecewise.cpp', 'least_squares_inplace()', 1632),
            ('ModelFactory.cpp', 'SplineCubicModel::fit()', 48),
            ('ModelFactory.cpp', 'MultiLineModel::fit()', 2880),
            ('ModelFactory.cpp', 'PolyModel::fit()', wrapper),
            ('ModelFactory.cpp', 'PolyModel::fit_regression()', 2760),
            ('ModelFactory.cpp', 'PolyModel::fit_compatible()', 896),
            ('ElisaPolynomialFit.hpp', 'solvers::elisa_polynomial_fit()', polynomial),
            ('CalibEngine.cpp', 'CalibEngine::fit()', 96),
            ('ICalibModel.hpp', 'ICalibModel::fit_with_diagnostics()', 24),
        ]
        if include_phases:
            entries += [
                ('ElisaPolynomialFit.hpp', 'elisa_polynomial_detail::diagonalize()', 1400),
                ('ElisaPolynomialFit.hpp', 'elisa_polynomial_detail::qr_shift()', 48),
                ('ElisaPolynomialFit.hpp', 'elisa_polynomial_detail::hypot0()', 456),
                ('ElisaFloatExpr.hpp', 'elisa_polynomial_precision::operator/()', 208),
                ('ElisaFloatExpr.hpp', 'elisa_polynomial_precision::rounded()', 104),
            ]
        with tempfile.TemporaryDirectory(prefix='calib-stack-test-') as tmp:
            Path(tmp, 'test.su').write_text(''.join(
                '%s:1:1:%s\t%d\tstatic\n' % entry for entry in entries))
            return subprocess.run([sys.executable, str(CHECKER), tmp],
                                  capture_output=True, text=True)

    def test_realistic_split_svd_chain_passes(self):
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
        self.assertIn('Poly SVD chain = 4752 B', result.stdout)

    def test_nested_svd_overflow_fails_even_with_small_individual_frames(self):
        result = self.check(polynomial=2200)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Poly SVD chain', result.stderr)

    def test_fallback_wrapper_cannot_hide_its_extra_live_frame(self):
        result = self.check(polynomial=800, include_phases=False, wrapper=904)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Poly QR fallback chain', result.stderr)

    def test_inlined_phase_is_counted_in_its_surviving_caller(self):
        result = self.check(polynomial=2500, include_phases=False)
        self.assertEqual(result.returncode, 0, result.stdout+result.stderr)


if __name__ == '__main__':
    unittest.main(verbosity=2)
