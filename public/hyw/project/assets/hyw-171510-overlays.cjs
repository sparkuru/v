const {chromium} = require('/app/projects/amahane-hikari/web/node_modules/playwright');

const assets = {
  'jaw-backfill-v2': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 690 747 L 705 750 L 735 755 L 760 759 L 775 752 L 800 726 L 830 702 L 860 676 L 890 628 L 900 576 L 905 593 L 895 657 L 870 695 L 840 722 L 810 747 L 780 774 L 761 792 L 730 789 L 700 785 L 690 785 Z"/></svg>`,
  'jaw-backfill-v3': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 630 560 C 710 540 830 550 920 560 L 925 770 C 900 820 840 860 780 875 L 650 865 C 630 800 620 650 630 560 Z"/></svg>`,
  'jaw-backfill-v4': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 690 745 L 705 746 L 720 750 L 740 753 L 760 754 L 780 738 L 800 720 L 820 704 L 840 688 L 860 670 L 880 645 L 890 620 L 900 560 L 910 600 L 900 625 L 890 683 L 880 705 L 860 730 L 840 748 L 820 764 L 800 780 L 780 798 L 760 813 L 740 812 L 720 809 L 700 806 L 690 806 Z"/></svg>`,
  'jaw-neck-backfill': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 690 745 L 705 746 L 720 750 L 740 753 L 760 754 L 780 738 L 800 720 L 820 704 L 840 688 L 860 670 L 880 645 L 890 620 L 900 560 L 910 600 L 900 625 L 890 683 L 880 705 L 860 730 L 840 748 L 820 764 L 800 780 L 780 798 L 760 813 L 740 812 L 720 809 L 700 806 L 690 806 Z"/><path fill="#4f446c" d="M 668 744 C 674 790 672 882 680 939 L 725 955 C 711 916 705 862 706 810 L 712 746 Z"/></svg>`,
  'neck-edge-cover-v2': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 688 909 C 688 922 694 940 706 951 L 749 987 C 770 1000 791 1007 810 1007 L 820 980 C 785 961 740 933 707 908 Z"/></svg>`,
  'neck-edge-cover-v3': `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254"><path fill="#4f446c" d="M 688 909 C 688 922 694 940 706 951 L 749 987 C 770 1000 791 1007 810 1007 L 820 980 C 785 961 740 933 707 908 Z"/><path fill="#4f446c" d="M 430 825 C 440 830 451 835 460 840 L 456 862 L 423 860 Z"/></svg>`,
};

(async () => {
  const browser=await chromium.launch({headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1254,height:1254},deviceScaleFactor:1});
  for(const [name, svg] of Object.entries(assets)){
    await page.setContent(`<html><style>html,body{margin:0;background:transparent}svg{display:block}</style>${svg}</html>`);
    await page.locator('svg').screenshot({path:`/app/.devhome/hyw-171510-${name}.png`,omitBackground:true});
  }
  await browser.close();
  console.log('Created two transparent vector-derived candidate patches.');
})().catch(error=>{console.error(error);process.exitCode=1;});
