"""Binary64 Taylor tables. All grids use exact multiples of 1/16."""
from decimal import Decimal as D, localcontext
from math import comb, factorial

from trans_abi import atan_ratio, doubles


def gamma(x, g, n):
    # Expand log Gamma(y+t) by Stirling, then translate back 16
    # steps to the argument x. Here y=x+16, x>=1/4.
    y = x+16
    def log(a, k):
        return a.ln() if k==0 else -(-1/a)**k/k
    lg = []
    for k in range(n+1):
        v = (y-D("0.5"))*log(y,k)
        v += log(y,k-1) if k else g[1]-y
        if k==1:
            v -= 1
        for j in range(1,14):
            m = 2*j-1
            v += g[3+j]*comb(m+k-1,k)*(-1)**k/y**(m+k)
        lg.append(v-sum(log(x+j,k) for j in range(16)))
    if x==1:
        lg[0] = D(0)
    # G' = G * (log G)' gives the other series by convolution.
    result = [lg[0].exp()]
    for k in range(1,n+1):
        result.append(sum(j*lg[j]*result[k-j] for j in range(1,k+1))/k)
    return result,lg


def inverse(x,op,n):
    # (a+b*t+c*t^2) f'' + (d+e*t) f' = 0.
    if op==5:
        a,b,c,d,e = 1-x*x,-2*x,-1,-2*x,-2
        f = [((1+x)/(1-x)).ln()/2,1/a]
    else:
        a,b,c,d,e = x*x+(1 if op==3 else -1),2*x,1,x,1
        f = [(x+a.sqrt()).ln(),1/a.sqrt()]
    for k in range(n-1):
        f.append(-((k+1)*(b*k+d)*f[k+1] + k*(c*(k-1)+e)*f[k])/(a*(k+1)*(k+2)))
    return f


def rows(op,x,g,n):
    if op in (10,11):
        # Circular derivatives repeat with period four.
        s,h = (sum((-1)**k*x**(2*k+j)/factorial(2*k+j) for k in range(30))
               for j in (1,0))
        return [(s,h,-s,-h)[(k+op-10)%4]/factorial(k) for k in range(n+1)]
    if op in (12,13):
        return [(x if op==12 else -x).exp()*(-1)**(op*k)/factorial(k) for k in range(n+1)]
    if op in (3,4,5):
        return inverse(x+1 if op==4 else x,op,n)
    if op in (8,9):
        return gamma(x,g,n)[op-8]
    if op in (6,7):
        # f''(x) = -2x f'(x). The constant term uses the erf series.
        v = sum(x*(-x*x)**k/((2*k+1)*factorial(k)) for k in range(50))
        f = [g[0]*v,g[0]*(-x*x).exp()]
        for k in range(n-1):
            f.append(-2*(x*(k+1)*f[k+1]+k*f[k])/((k+1)*(k+2)))
        return f if op==6 else [1-f[0]]+[-v for v in f[1:]]
    sh,ch = (x.exp()-(-x).exp())/2,(x.exp()+(-x).exp())/2
    if op==2:
        f = [sh/ch]
        for k in range(n):
            f.append((int(k==0)-sum(f[j]*f[k-j] for j in range(k+1)))/(k+1))
        return f
    return [(sh,ch)[(op+k)%2]/factorial(k) for k in range(n+1)]


def emit(g):
    out = []
    with localcontext() as ctx:
        ctx.prec = 60
        for op in range(14):
            for i in range(1,17):
                # Only the guarded intervals can reach a row.
                if (op in (4,8,9) and i<4) or (op==5 and i>12):
                    out.extend([0]*22)
                    continue
                f = rows(op,D(i)/16,g,20)
                h = float(f[0])
                out.extend([h, f[0]-D(h), *f[1:]])
    doubles("ordinary",out)


def tails():
    # exp(x*x)*erfc(x) about the middle of each eighth of an octave from 1
    # to 32, as f' = 2x f - 2/sqrt(pi). The recurrence loses over 40 digits.
    out = []
    with localcontext() as ctx:
        ctx.prec = 140
        s = 1 << 460
        flat = 2/(D(16*atan_ratio(1,5,s)-4*atan_ratio(1,239,s))/s).sqrt()
        for cell in range(40):
            x = D(2*(cell%8)+17)/16*2**(cell//8)
            if x<3:
                v = sum(x*(-x*x)**k/((2*k+1)*factorial(k)) for k in range(200))
                f = [(x*x).exp()*(1-flat*v)]
            else:
                v = x
                for i in range(1200,0,-1):
                    v = x+D(i)/2/v
                f = [flat/2/v]
            f.append(2*x*f[0]-flat)
            for k in range(1,14):
                f.append(2*(x*f[k]+f[k-1])/(k+1))
            out.extend([f[0], f[0]-D(float(f[0])), *f[1:]])
    doubles("tails",out)
