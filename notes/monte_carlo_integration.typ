= Monte Carlo Integration

== The Monte Carlo Estimator

The Monte Carlo estimator approximates the value of an arbitrary integral.
Given a 1-dimensional definite integral $integral_a^b f(x) dif x$, and a supply of independent, identically uniformly distributed random variables $X_i in [a, b]$,
the expected value of the Monte Carlo estimator

$
F_n = (b-a)/n sum_(i = 1)^n f(X_i)
$

is equal to the integral.

This can be easily extended to higher dimensions.
Consider the 3-dimensional integral

$
integral_(z_0)^(z_1) integral_(y_0)^(y_1) integral_(x_0)^(x_1) f(x, y, z) dif x dif y dif z.
$

If samples $X_i = (x_i, y_i, z_i)$ are chosen uniformly from the cube from $[x_0,x_1] times [y_0, y_1] times [z_0, z_1]$, then
the PDF $p(X)$ is equal to the constant value

$
1/(x_1 - x_0) dot 1/(y_1 - y_0) dot 1/(z_1 - z_0)
$

And the corresponding estimator is

$
n/(x_1 - x_0) dot 1/(y_1 - y_0) dot 1/(z_1 - z_0) sum_(i=1)^n f(X_i)
$

The random variables do not necessarily have to be uniform using a generalized estimator

$
F_n = 1/n sum_(i = 1)^n f(X_i)/p(X_i),
$

with the limitation that $p(x)$ must be nonzero for all $x$ where $|f(x)| > 0$.

Since the Monte Carlo estimator is unbiased, its error is equal to its variance,
and the variance is 

