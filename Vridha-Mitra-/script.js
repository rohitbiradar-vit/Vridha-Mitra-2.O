/* ==========================================================
        VariRakshak Landing Page JavaScript
========================================================== */

"use strict";

/* ==========================================================
                NAVBAR SCROLL EFFECT
========================================================== */

const navbar = document.querySelector(".navbar");

window.addEventListener("scroll", () => {

    if (window.scrollY > 80) {

        navbar.classList.add("scrolled");

    } else {

        navbar.classList.remove("scrolled");

    }

});

/* ==========================================================
                SMOOTH SCROLL
========================================================== */

document.querySelectorAll('a[href^="#"]').forEach(anchor => {

    anchor.addEventListener("click", function (e) {

        e.preventDefault();

        const target = document.querySelector(this.getAttribute("href"));

        if (target) {

            target.scrollIntoView({

                behavior: "smooth"

            });

        }

    });

});

/* ==========================================================
            SCROLL TO TOP BUTTON
========================================================== */

const scrollBtn = document.createElement("button");

scrollBtn.id = "scrollTopBtn";

scrollBtn.innerHTML = '<i class="fas fa-arrow-up"></i>';

document.body.appendChild(scrollBtn);

window.addEventListener("scroll", () => {

    if (window.pageYOffset > 300) {

        scrollBtn.style.display = "block";

    } else {

        scrollBtn.style.display = "none";

    }

});

scrollBtn.addEventListener("click", () => {

    window.scrollTo({

        top: 0,

        behavior: "smooth"

    });

});

/* ==========================================================
            ACTIVE NAVIGATION LINK
========================================================== */

const sections = document.querySelectorAll("section");

const navLinks = document.querySelectorAll(".navbar .nav-link");

window.addEventListener("scroll", () => {

    let current = "";

    sections.forEach(section => {

        const sectionTop = section.offsetTop - 120;

        const sectionHeight = section.clientHeight;

        if (window.scrollY >= sectionTop) {

            current = section.getAttribute("id");

        }

    });

    navLinks.forEach(link => {

        link.classList.remove("active");

        if (link.getAttribute("href") === "#" + current) {

            link.classList.add("active");

        }

    });

});

/* ==========================================================
                BUTTON RIPPLE EFFECT
========================================================== */

const buttons = document.querySelectorAll(".btn");

buttons.forEach(button => {

    button.addEventListener("click", function (e) {

        const circle = document.createElement("span");

        const diameter = Math.max(this.clientWidth, this.clientHeight);

        const radius = diameter / 2;

        circle.style.width = circle.style.height = `${diameter}px`;

        circle.style.left = `${e.clientX - this.offsetLeft - radius}px`;

        circle.style.top = `${e.clientY - this.offsetTop - radius}px`;

        circle.classList.add("ripple");

        const ripple = this.getElementsByClassName("ripple")[0];

        if (ripple) {

            ripple.remove();

        }

        this.appendChild(circle);

    });

});

/* ==========================================================
            IMAGE HOVER ZOOM
========================================================== */

const images = document.querySelectorAll("img");

images.forEach(image => {

    image.addEventListener("mouseenter", () => {

        image.style.transition = ".4s";

        image.style.transform = "scale(1.03)";

    });

    image.addEventListener("mouseleave", () => {

        image.style.transform = "scale(1)";

    });

});

/* ==========================================================
            CONSOLE MESSAGE
========================================================== */

console.log("VariRakshak Frontend Loaded Successfully");
/* ==========================================================
                STATISTICS COUNTER
========================================================== */

const counters = document.querySelectorAll(".stat-card h2");

const startCounter = (counter) => {

    const text = counter.innerText.trim();

    const number = parseInt(text.replace(/[^0-9]/g, "")) || 0;

    const suffix = text.replace(/[0-9]/g, "");

    let count = 0;

    const increment = Math.max(1, Math.ceil(number / 150));

    const updateCounter = () => {

        count += increment;

        if (count >= number) {

            counter.innerText = number.toLocaleString() + suffix;

        } else {

            counter.innerText = count.toLocaleString() + suffix;

            requestAnimationFrame(updateCounter);

        }

    };

    updateCounter();

};

const counterObserver = new IntersectionObserver((entries, observer) => {

    entries.forEach(entry => {

        if (entry.isIntersecting) {

            startCounter(entry.target);

            observer.unobserve(entry.target);

        }

    });

}, {

    threshold: 0.5

});

counters.forEach(counter => {

    counterObserver.observe(counter);

});

/* ==========================================================
                SCROLL REVEAL ANIMATION
========================================================== */

const revealElements = document.querySelectorAll(

    ".feature-card, .step-box, .info-box, .stat-card"

);

const revealObserver = new IntersectionObserver((entries) => {

    entries.forEach(entry => {

        if (entry.isIntersecting) {

            entry.target.classList.add("fade-in");

        }

    });

}, {

    threshold: 0.2

});

revealElements.forEach(item => {

    revealObserver.observe(item);

});

/* ==========================================================
                HERO PARALLAX EFFECT
========================================================== */

const hero = document.querySelector(".hero");

window.addEventListener("scroll", () => {

    const scroll = window.pageYOffset;

    if (hero) {

        hero.style.backgroundPositionY = scroll * 0.5 + "px";

    }

});

/* ==========================================================
                LOADER
========================================================== */

window.addEventListener("load", () => {

    const loader = document.querySelector(".loader");

    if (loader) {

        setTimeout(() => {

            loader.style.opacity = "0";

            loader.style.visibility = "hidden";

        }, 800);

    }

});

/* ==========================================================
                HERO IMAGE FLOAT
========================================================== */

const heroImage = document.querySelector(".hero-image");

if (heroImage) {

    let angle = 0;

    setInterval(() => {

        angle += 0.03;

        heroImage.style.transform =

            `translateY(${Math.sin(angle) * 8}px)`;

    }, 20);

}

/* ==========================================================
                TYPING EFFECT
========================================================== */

const heroTitle = document.querySelector(".hero h1");

if (heroTitle) {

    const originalText = heroTitle.innerText;

    heroTitle.innerText = "";

    let i = 0;

    function typeWriter() {

        if (i < originalText.length) {

            heroTitle.innerText += originalText.charAt(i);

            i++;

            setTimeout(typeWriter, 35);

        }

    }

    setTimeout(typeWriter, 500);

}

/* ==========================================================
                CARD HOVER SHADOW
========================================================== */

const cards = document.querySelectorAll(

    ".feature-card, .step-box, .stat-card"

);

cards.forEach(card => {

    card.addEventListener("mouseenter", () => {

        card.style.boxShadow =

            "0 20px 40px rgba(0,0,0,0.18)";

    });

    card.addEventListener("mouseleave", () => {

        card.style.boxShadow = "";

    });

});

/* ==========================================================
                PAGE READY MESSAGE
========================================================== */

console.log("Animations Initialized Successfully");