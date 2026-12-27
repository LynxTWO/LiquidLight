// Fitted wetting laws for metallic, opaque and translucent coatings. Units are
// in units of the bead radius before rupture, time in seconds since release.
float accumulation(float age){
    return smoothstep(-2.25,-.18,age)*(1-smoothstep(0,.086,age));
}
float yellowInclusion(float2 q){
    return 1-smoothstep(.176,.236,length(q-float2(.344,.64)));
}
float wetRadius(float a,int kind){
    // Fast capillary front, then a slower spreading lamella.
    float tail=sqrt(.09+a)-.3;
    if(kind==1)return 1+.736*(1-exp(-13.56*a))+.081*(1-exp(-2.88*a))+.322*tail+.089*smoothstep(1.28,2.21,a);
    if(kind==2)return 1+.45*(1-exp(-8*a))+.43*(1-exp(-2.7*a))+.085*tail;
    if(kind==4)return 1+.84*(1-exp(-10.2*a))+.32*(1-exp(-1.7*a))+.115*tail;
    if(kind==5)return 1+1.08*(1-exp(-15.2*a))+.56*tail;
    if(kind==6)return 1+.743*(1-exp(-13.1*a))+.328*(1-exp(-3.84*a))+.169*tail;
    if(kind==7)return 1+.493*(1-exp(-21.4*a))+.458*smoothstep(.033,.236,a)+.201*tail;
    if(kind==8)return 1+.67*(1-exp(-52*a))+.242*(1-exp(-4.91*a))+.174*tail;
    if(kind==9)return 1+.4*(1-exp(-14.6*a))+.105*(1-exp(-3.2*a))+.128*tail;
    if(kind==10)return 1+.185*(1-exp(-9.2*a))+.114*(1-exp(-2.3*a))+.054*tail;
    if(kind==11)return 1+.982*(1-exp(-9.2*a))+.31*tail;
    if(kind==12 || kind==13)return 1+.666*(1-exp(-13.3*a))+.238*(1-exp(-3.4*a))+.155*tail;
    if(kind==14)return 1+.22*(1-exp(-17*a))+.118*tail;
    if(kind==15)return 1+1.046*(1-exp(-37*a))+.336*(1-exp(-5.7*a))+.36*tail;
    if(kind==16)return 1+.032*(1-exp(-17*a))+.091*tail;
    return 1+1.72*(1-exp(-8.75*a))+1.32*tail;
}
float2 wetOrigin(float2 v,float a,int kind){
    float2 currentShift=v*(a*(kind==4 || kind>=6?.061:.24));
    if(kind==1)currentShift=float2(.594,-.261)*(1-exp(-26*a))+float2(-.141,-.159)*a+.065*v*a;
    if(kind==3){
        float drift=a*rsqrt(1+.031*a*a);
        currentShift=float2(1.67,2.49)*(1-exp(-1.93*a))+float2(.896,2.154)*drift;
    }
    if(kind==6)currentShift+=float2(-.217,-.216)*(1-exp(-6.3*a));
    if(kind==7)currentShift+=float2(.053,.081)*a;
    if(kind==9)currentShift+=float2(-.113,.139)*saturate(a);
    if(kind==11)currentShift+=float2(-.08,-.35)*a;
    if(kind==13)currentShift+=float2(.16,-.15)*(1-exp(-7*a));
    if(kind==14)currentShift+=float2(.126,.11)*(1-exp(-12*a))+float2(-.19,.138)*saturate(.4*a);
    if(kind==16)currentShift+=float2(-.84,1.74)*(1-exp(-36*a));
    if(kind==2)currentShift+=float2(.043,.086)*a;
    if(kind==4){
        // The first film opens above the gold bead, then the rising current
        // pulls it clear, carrying the floating flakes with it.
        currentShift+=float2(-.05,-1.022)*smoothstep(.18,3.685,a);
        currentShift+=float2(-.072,-.184)*sin(a*.78);
    }
    if(kind==5)currentShift+=float2(-.167,.345)*sin(a*.94);
    return currentShift;
}
float wetSpin(float a,float seed){
    return .054*a*sin(seed)+.071*sin(1.34*a);
}
float4 spreadFilm(Bead b,int kind){
    float a=max(b.state.x,0),seed=b.state.z;
    float2 v=spillVelocity(b.sphere.xy,b.sphere.z,seed);
    float2 p=b.q-wetOrigin(v,a,kind);
    float radius=wetRadius(a,kind);
    float2 film=p;
    // Behind the moving white core the binder leaves a pale trail. It
    // first pushes red pigment aside, then draws it into thin folds.
    if(kind==3){
        float wake=1-exp(-2.26*a);
        float trail=(1-smoothstep(-.61,.64,p.y/radius))*wake;
        film.x-=p.y*.175*trail;
        film.x*=1-.159*smoothstep(.054,1.23,a);
        film.y*=1-.57*trail;
    }
    float2 uv=turn(film,-wetSpin(a,seed))/radius;
    float r=length(uv);
    if(kind==3){
        float2 w=uv*uv;
        r=lerp(r,sqrt(sqrt(dot(w,w))),smoothstep(.02,1.44,a)*.672);
    }
    clip(1.46-r);
    float wet=1-exp(-a*6.8);
    bool lasting=(kind==9 || kind==10 || kind==14 || kind==2 || kind==12 || kind==13);
    float thin=smoothstep(kind==1?1.89:kind==4 || kind==6 || kind==7?3.74:.46,7.24,a);
    if(lasting)thin=smoothstep(5.82,10.94,a);
    float2 phase=seed+float2(-.079,.11)*a;
    float2 q=spiral(uv,float2(.19,-.36),wet*(.61+.13*a),.55);
    q=spiral(q,float2(-.26,.28),-wet*(.48+.25*a),.53);
    float2 eddy=N(uv*3.16+phase).xy;
    q+=.127*wet*N(q*2.17-phase).yz;
    q+=.054*wet*N(q*5.62+phase).xz;
    q+=.016*wet*N(q*14.6-phase).wy;
    float streak=fb(q*float2(4.3,2.3)+phase);
    float wave=dot(eddy,uv)*(.026+.043*thin)+.008*N(uv*36+phase).z;
    float edge=r-1+wet*wave;
    float2 at=underCap(b.sphere.xy+b.q*b.sphere.z);
    float h=heightAt(at);
    float mean;
    float3 substrate=pigmentAt(at,h,mean);
    float deposit=1-smoothstep(-.079-.21*thin,.045+.076*thin,edge);
    float3 pigment=b.dye.rgb;
    [branch]if(kind==1){
        // The metallic binder stays gold. A darker lobe of displaced
        // scarlet paint travels just outside the bright central film.
        float glow=exp2(-6*dot(q,q));
        // Displaced red pigment gathers on the trailing side. As the
        // tension relaxes, small fingers break up the capillary ring.
        float gather=saturate(.43+.47*uv.y-.19*uv.x+.37*streak);
        float mixTime=smoothstep(.16,1.48,a);
        edge+=mixTime*(.030*streak+.039*dot(uv,eddy));
        float mote=N(q*35+phase).w+.37*N(q*72-phase).y;
        float3 gold=lerp(float3(.911,.599,.087),float3(.929,.657,.094),saturate(a));
        gold+=float3(.044,.072,.024)*(.64*streak+.72*glow+.41*mote);
        // An oblique break leaves a thinner, briefly translucent leading
        // edge. Fine fingers appear before the surface tension smooths them.
        float2 ray=uv/max(.1,r);
        float flare=exp(-9.8*a);
        float leading=smoothstep(-.46,.93,uv.x)*flare;
        float spines=N(ray*54+phase).x+.468*N(ray*108-phase).y;
        edge+=flare*(.052*spines+.023*streak);
        float capillary=exp2(-abs(edge)*9);
        float red=smoothstep(-.082-.067*gather,.073,edge+.076*streak+.025*mote);
        float backlight=saturate(.38+.62*uv.x-.23*uv.y+.17*streak);
        gold+=float3(.047,.113,.025)*(backlight-.38);
        pigment=lerp(gold,float3(.978,.182,.034),red);
        float swirls=N(q*10+phase).x+.6*N(q*16-phase).y;
        pigment+=.097*capillary*mote+float3(.026,.040,.015)*swirls;
        pigment=lerp(pigment,substrate,leading*.321);
        pigment+=float3(.12,.099,.08)*exp2(-abs(edge-.04)*32.)*leading;
        float reach=mixTime*gather*(.075+.124*streak+.084*eddy.y);
        deposit=1-smoothstep(-.063-.28*thin-.212*flare,.137+.048*thin+.085*flare,edge+.022*mote-reach);
        if(b.sphere.z<.045){
            float halo=saturate(1-smoothstep(-.009,.343,edge+.119*streak-.079*uv.y));
            float bleed=.69*halo*smoothstep(.026,.188,a);
            float film=deposit+(1-deposit)*bleed;
            pigment=lerp(float3(.89,.072,.17),pigment,deposit/max(film,.001));
            deposit=film;
        }
        pigment=lerp(pigment,substrate,saturate(.009+.025*wet+.20*thin+.08*streak*thin));
    }else if(kind==2){
        // Keep some of the orange from the inside of the original lens.
        // Turquoise paint enters from the left, folding around that dye.
        float2 vein=lerp(q,uv,.31)-float2(.104,.061);
        vein.x+=.084*sin(9*vein.y+1.2+2.1*streak)+.049*sin(16*vein.y-.84*a);
        float2 covered=vein*float2(.962,.702);
        float2 map=clamp(.5+.53*vein,.06,.94);
        float3 saved=capPigment.SampleLevel(repeatLinear,float3(b.atlas.xy+map*b.atlas.z,b.atlas.w),0).rgb;
        float ridge=sin(25*vein.x+4.8*streak+3*vein.y);
        float orange=smoothstep(-.164,.446,saved.r-saved.b+.181*streak-.191*ridge-.256);
        float lobe=1-smoothstep(.357,.732,length(covered)+.172*streak);
        float wash=saturate(lobe*(.298+.865*orange)+.166*streak+.06*wet);
        pigment=lerp(float3(.21,.786,.674),float3(1,.70,.208),wash);
        pigment+=.049*streak+.014*N(q*61).z;
        pigment=lerp(pigment,substrate,saturate(.09*wet+.25*thin+.056*streak));
    }else if(kind>=4 && kind<=7){
        // Swirls from the underlying blue and amber paint survive the opening.
        float2 vein=q+.064*float2(streak,sin(5*q.y+4*streak));
        float2 map=clamp(.5+.52*vein,.057,.943);
        float3 saved=capPigment.SampleLevel(repeatLinear,float3(b.atlas.xy+map*b.atlas.z,b.atlas.w),0).rgb;
        float marbling=smoothstep(-.10,.24,vein.x-.23*sin(4.35*vein.y+.081*a)-.24*streak);
        marbling=lerp(marbling,.5+.5*sin(14*vein.x+5*vein.y+7*streak),.47);
        if(kind==4 || kind==6 || kind==7){
            float3 dye=lerp(float3(.088,.593,.603),float3(.994,.549,.085),marbling);
            float3 metallic=lerp(.44*saved+.56*dye,float3(.927,.535,.083),smoothstep(.531,1.044,r+.17*streak));
            if(kind==6){
                float ridge=exp2(-17*abs(vein.x+.312*vein.y+.111+.114*streak));
                float3 gold=float3(.996,.684,.163);
                float3 blueGreen=lerp(float3(.179,.602,.55),float3(.563,.647,.432),.5+streak);
                metallic=lerp(.32*saved+.68*blueGreen,gold,saturate(.38*marbling+.85*ridge+.56*smoothstep(.66,.96,r)+.082-.135*vein.x));
            }
            if(kind==7){
                float fold=abs(uv.x+.39+.061*sin(6*uv.y+2*streak)+.053*streak);
                float3 scarlet=lerp(float3(.303,.093,.249),float3(.932,.126,.086),saturate(.123+.43*marbling+.81*exp2(-7*fold)+.23*uv.x));
                float2 l=vein-float2(.18,-.17);
                float orange=(1-smoothstep(.277,.813,length(l)+.2*streak));
                float3 flame=lerp(scarlet,lerp(saved,float3(1,.651,.281),.77),orange);
                flame=lerp(flame,float3(.221,.57,.547),.32*orange*smoothstep(-.04,.45,uv.x));
                metallic=lerp(flame,float3(.959,.425,.164),smoothstep(.87,.997,r+.056*streak));
            }
            float ring=smoothstep(-.078,.066,edge+.072*streak);
            pigment=lerp(metallic,float3(.89,.135,.083),ring);
            deposit=1-smoothstep(-.021-.26*thin,.152+.051*thin,edge);
        }else{
            float streakCenter=uv.x+.111+.477*uv.y+.186*sin(3*uv.y-.57*a)+.093*streak;
            float throat=exp2(-11*streakCenter*streakCenter-.716*uv.y*uv.y);
            float3 violet=lerp(float3(.328,.073,.269),float3(.53,.114,.292),marbling);
            pigment=lerp(saved,lerp(violet,float3(.112,.159,.405),throat),.723);
            deposit=1-smoothstep(-.28-.36*thin,.063+.16*thin,edge+.127*streak);
            pigment+=.072*exp2(-14*abs(streakCenter+.23))*wet;
        }
        pigment*=1+.17*streak;
        pigment=lerp(pigment,substrate,.09+.24*thin);
    }else if(kind>=8){
        // The colored lacquer can flash open in one video frame. Very
        // different dyes share the same physical boundary and thickness.
        float2 inner=q*rsqrt(1+.65*dot(q,q));
        float2 map=.5+.52*inner;
        float3 saved=b.dye.rgb;
        if(b.state.w>0)saved=capPigment.SampleLevel(repeatLinear,float3(b.atlas.xy+map*b.atlas.z,b.atlas.w),0).rgb;
        float opened=1-exp(-19*a);
        float rim=smoothstep(-.16,.021,edge+.017*streak);
        float ring=exp2(-24*abs(edge));
        float wetBoundary=edge+.037*streak*opened;
        float3 body=lerp(saved,b.dye.rgb,.46);
        if(kind==8){
            // Cyan, blue, chartreuse and peach preserve their inner swirls.
            float curl=sin(12*length(q-.15)+5.6*streak);
            float3 fringe=body*.84;
            if(medium.y==38 && body.r>.68)fringe=float3(.41,.685,.28);
            if(medium.y==35)body=lerp(body,float3(.14,.75,.99),.48);
            if(medium.y==33)body*=float3(.85,1.15,1.098);
            if(medium.y==38 && body.b>.81)body+=float3(.009,.044,.008);
            if(medium.y==38 && body.r>.68){
                body=lerp(body,float3(.993,.724,.416),.69);
                rim=smoothstep(-.239,.023,edge+.044*streak);
            }
            if(medium.y==34)fringe*=float3(.73,.793,.748);
            pigment=lerp(body,fringe,.875*rim)+.037*streak+.011*curl;
            pigment+=.045*ring;
        }else if(kind==9 || kind==14 || kind==10){
            // A dense floating yolk remains in place as its transparent
            // outer film fails. Swirls of thinner pigment collect at its edge.
            float dark=exp2(-5*abs(edge+.071*streak));
            float stroke=sin(23*length(q)+8*streak+3*q.y);
            float amber=saturate(.327+.406*streak+.093*stroke+.41*rim);
            if(kind==10){
                float blend=smoothstep(.52,1.52,a);
                pigment=lerp(float3(.653,.081,.012),float3(.959,.289,.027),saturate(blend*(.51+amber)));
                pigment=lerp(pigment,float3(.986,.79,.31),dark*.86*blend);
                pigment=lerp(pigment,saved,.123);
            }else{
                float3 honey=lerp(float3(1,.693,.011),float3(.761,.399,.039),amber);
                if(kind==14){
                    honey=lerp(float3(1,.715,.006),float3(.983,.586,.007),.66*amber);
                    honey+=float3(.012,.095,0)*(1-smoothstep(.26,.766,length(q)+streak*.21));
                }else{
                    wetBoundary+=.112*opened*(dot(eddy,uv)+streak);
                    honey+=float3(.12,.067,.014);
                    honey*=1-.21*dark;
                }
                if(kind==14)wetBoundary+=.084*opened*(streak+.52*sin(3*atan2(uv.y,uv.x+1e-6)));
                pigment=honey+.055*streak;
            }
        }else if(kind==11){
            // The pink skin folds inwards. A thicker curved white lip
            // descends on one side of the opening as red paint enters.
            float bloom=1-exp(-20*a);
            float2 petal=turn(p+float2(.15,.083)+float2(.0,.14)*bloom+float2(0,.192)*smoothstep(.041,.434,a),-.49*a);
            petal/=1+.24*sqrt(a);
            petal+=.086*eddy+.077*streak;
            float2 curled=spiral(petal,float2(-.193,-.165),.94+1.16*bloom,.72);
            float distance=length(curled*float2(1.13,.954));
            float ribbon=cos(17.6*distance+3.41*streak-1.13*a);
            float bowl=1-smoothstep(.313,.538,distance+.041*streak);
            float milk=1-smoothstep(.53,1.37,length(petal)+.136*streak);
            float thick=exp2(-15*abs(distance-.514-.069*streak));
            float crescent=exp2(-18*abs(length(petal*float2(.973,.81))-.555))*smoothstep(.047,.623,petal.y);
            float pearl=exp2(-17*abs(length(curled-float2(.037,-.254))-.273));
            float3 pink=lerp(float3(.953,.513,.649),float3(1,.818,.877),saturate(.63+.239*uv.y+.33*streak+.085*ribbon));
            pigment=lerp(pink,substrate,.043+.58*smoothstep(.44,1.24,r));
            float3 cream=float3(.995,.903,.973)+.044*ribbon+.028*streak;
            cream-=float3(.046,.19,.117)*bowl;
            pigment=lerp(pigment,cream,saturate(.877*milk+.121*streak));
            pigment+=float3(.068,.113,.094)*saturate(.76*thick*smoothstep(-.44,.19,curled.x)+1.04*crescent+.87*pearl*smoothstep(-.37,.32,-petal.x));
            wetBoundary+=.13*streak-.095*uv.x;
        }else if(kind==12 || kind==13){
            float2 vein=q+.181*streak;
            float arm=sin(13*vein.x+4*cos(4*vein.y)+3*streak);
            float orange=smoothstep(-.18,.31,.812*arm-.418*vein.y+streak);
            float3 basePaint=kind==13?float3(.42,.745,.882):float3(.419,.729,.721);
            float3 mixed=lerp(basePaint,float3(.986,.673,.332),(kind==12?.535:.41)*orange);
            mixed=lerp(mixed,saved,.252*(1-rim));
            mixed+=float3(.073,.025,.053)*smoothstep(.18,.93,r);
            float whirl=length(vein-float2(-.12,.23))+.17*streak;
            if(kind==13){
                // Tangential pull at the split folds a thin orange thread
                // back around itself. The detached white binder trails below
                // the much slower, still round, floating core.
                float2 trail=uv+float2(.103,.072)-.035*eddy;
                float2 sweep=spiral(trail,float2(-.495,-.188),2.67+.801*wet,.344);
                sweep=spiral(sweep,float2(.169,-.086),.74-.71*wet,.319);
                float arm1=abs(sweep.x+.414-.114*cos(5.1*sweep.y+.34*a)+.061*streak);
                float streamer=exp2(-9*arm1)*(1-smoothstep(.49,.864,abs(trail.y)));
                float bend=length(float2(.98,.93)*(trail-float2(.073,-.081)))+.053*streak;
                float arc=exp2(-9*abs(bend-.364-.144*trail.x));
                float rise=smoothstep(.026,.636,a);
                float dyeFront=smoothstep(-.22,.154,rise*1.20-.466-trail.x+.152*streak);
                float flame=saturate(.99*streamer+.834*arc+.37*orange)*dyeFront;
                float3 haze=lerp(float3(.435,.738,.793),float3(.903,.771,.667),.46-.42*uv.y+.126*streak);
                mixed=lerp(mixed,haze,.637);
                mixed=lerp(mixed,float3(1,.589,.264),flame);
                float2 base=b.q-float2(-.037,.319);
                float poolSize=1-.322*(1-exp(-9*a))-.34*smoothstep(.178,.724,a);
                float d=length(base*float2(.92,1.019))/poolSize+.064*streak;
                float pale=1-smoothstep(.866,1.235,d);
                float caustic=exp2(-16*abs(d-.854))*smoothstep(-.18,.34,base.y-.392*base.x);
                float3 binder=lerp(float3(.372,.734,.903),float3(.876,.984,1),.173+.737*caustic+.107*streak);
                mixed=lerp(mixed,binder,.947*pale*(1-smoothstep(.52,1.17,a)));
                wetBoundary+=.064*streak*wet;
                mixed=lerp(mixed,substrate,.44*smoothstep(.68,1.053,r));
            }
            pigment=lerp(mixed,substrate,.039+.15*rim)+.035*streak;
            if(kind==12)pigment=lerp(pigment,float3(.082,.795,.698),.53*smoothstep(1.,3.6,a));
        }else if(kind==15){
            float shade=saturate(.225+.33*r+.61*rim+.22*streak-.22*uv.y+.14*uv.x);
            pigment=lerp(float3(.923,.588,.093),float3(.142,.093,.018),shade);
            float glow=exp2(-10*abs(edge+.041*streak));
            pigment=lerp(pigment,float3(.036,.85,.674),saturate(1.11*glow+.24*ring));
            wetBoundary-=.069;
        }else{
            // A thin blue run drains into the larger tangerine cap.
            float flow=saturate(.26+.67*opened+.151*streak);
            pigment=lerp(saved,lerp(substrate,float3(.213,.339,.61),.56),flow);
            wetBoundary+=.387*opened+.132*streak;
        }
        pigment=lerp(pigment,substrate,saturate(.047*wet+.273*thin+.239*thin*streak));
        wetBoundary+=.148*thin*streak;
        deposit=1-smoothstep(-.059-.216*thin,.029+.132*thin,wetBoundary);
    }else{
        // Milky binder advances ahead of the dense white center. A yellow
        // paint inclusion travels with the lower face of the center.
        float2 inside=turn(p,-wetSpin(a,seed))/(1+2.24*(1-exp(-.922*a)));
        inside*=float2(1.023,.955);
        inside+=.135*wet*eddy;
        float d=length(inside);
        float boundary=d-1+wave;
        float core=1-smoothstep(-.09,.16,boundary);
        float rim=exp2(-19*abs(boundary));
        float swirl=.5+.5*cos(22*length(q)+13*streak);
        float light=streak*.046+.024*swirl+.064*rim;
        pigment=float3(.983,.888,.917)+light+core*float3(.011,.012,.02);
        pigment-=float3(.02,.047,.043)*smoothstep(.035,.942,a);
        pigment=lerp(pigment,substrate,.017+.095*saturate(.72-core)+thin*.29);
        pigment+=.019*exp2(-9*abs(boundary+.13))-.023*exp2(-18*abs(boundary-.16));
        float puff=smoothstep(.45,1.66,a);
        float2 bottom=p-float2(.19,.33)*(1-exp(-a*1.73));
        bottom.y-=.15*a;
        bottom.x+=.305*smoothstep(.31,.84,a);
        bottom+=.058*puff*N(bottom*9.7+phase).zw;
        float pip=yellowInclusion((bottom-.128*puff*eddy)/(1+.45*puff));
        pigment=lerp(pigment,float3(1,.899,.208),pip*(1-smoothstep(2.1,3.76,a)));
        deposit=1-smoothstep(-.113-.17*thin,.042+.078*thin,edge);
        deposit*=.963+.037*core;
    }
    // Opaque in the body at first. As the film thins the substrate
    // shows through, with a moving, irregular boundary of weak pigment.
    float dilution=thin*(.46+.26*streak+.19*saturate(r));
    float opacity=smoothstep(0,kind==1 || kind==8?.019:.029,a)*(1-smoothstep(kind==4 || kind==6 || kind==7?4.46:2.75,8.6,a));
    if(lasting)opacity=smoothstep(0,.029,a)*(1-smoothstep(6.31,11.61,a));
    deposit*=saturate(1-dilution)*(1-smoothstep(1.31,1.455,r));
    return float4(finishColor(pigment),deposit*opacity*outputMode.y);
}
