# DMath compatibility code attribution

`src/database/calibfit/solvers/ElisaMarquardt.hpp`, `ElisaHillFit.hpp`,
`Elisa4Fit.hpp`, `Elisa5Fit.hpp`, `ElisaLogistic3Fit.hpp` and `ElisaPolynomialFit.hpp` adapt numerical routines from
Jean Debord's DMath Pascal library, corroborated against the supplied ELISACalc
executable's numerical instruction flow. It is not represented as an independent,
uninfluenced implementation.

Original copyright notices in the referenced units:

- `optim.pas`, version 2.1: (c) J. Debord, June 2001.
- `Matrices.pas`: (c) J. Debord, May 2001.
- `Regress.pas`, `fithill.pas` and `fitlogis.pas`: (c) J. Debord, August 2000.

Adapted portions are the complete-pivot Gauss–Jordan method, bracketing/golden
line search, Marquardt iteration, Hill's weighted log-linear initialization,
and the polynomial path's bidiagonal SVD, singular-value cutoff and solution.
The C++ adaptation was modified on 2026-11-17 to use fixed-capacity storage,
standard C++11 math, explicit finite/domain checks, bounded work and the EXE's
5% initial-asymptote increment. The integration preserves existing float
coefficient order and retains the previous robust fitting path when the
compatibility candidate is unusable.

The 2026-11-18 adaptation of the no-constant Logistic initialization uses
the weighted regression of interior calibrators, the executable's 5% endpoint
extension and three unconstrained Marquardt coordinates.

The standard five-parameter Logis3 path uses the executable's squared
log-logit initialization with E=0.5, the 5% asymptote extension, its analytic
Jacobian and the same Marquardt iteration. Legal stored-float candidates are
checked for concentration resolution before use.

The polynomial adaptation retains raw concentration powers and the original
`N * MACHEP * max(singular value)` cutoff. `ElisaFloatExpr.hpp` supplies bounded
software intermediate precision using TwoSum/FMA residuals while matrices and
assigned scalars remain double; it does not emulate x87's extended exponent
range. The polynomial wire payload remains float coefficients in local powers
of `(x - x0)`. Regression splines and polynomials with knots retain their
normalized QR regression path.

License source: the author's DMath SourceForge project explicitly identifies
its license as GNU Library or Lesser General Public License version 2.0:
https://sourceforge.net/projects/dmath/
The author's own website links that project:
https://www.unilim.fr/pages_perso/jean.debord/tpmath/tpmath.htm
These primary pages were checked on 2026-11-17. The LGPL version 2.0 text is
included as `DMath-LGPL-2.0.txt`; the referenced GPL version 2 text is included as
`DMath-GPL-2.0.txt`. No additional linking exception is claimed here.

Reference source version (read during the adaptation):
https://sources.debian.org/src/mricron/1.0.20190902%2Bdfsg-2/npm_precl/dmath/
Debian's separate `fpmath/*` LGPL-2.1+ stanza is not being used to infer an
unverified license version for `npm_precl/dmath/*`.

The adapted file is distributed under the GNU Library General Public License,
version 2. It is provided without any warranty, including implied warranties
of merchantability or fitness for a particular purpose. See the full license
text. Distribution of binaries incorporating this adaptation must meet the
applicable LGPL requirements; this notice does not assert that an entire
application, firmware image or its distribution method has already been audited
for compliance.
