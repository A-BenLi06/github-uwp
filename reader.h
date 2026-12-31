void sourceCode(S text,S language){
        using Windows::UI::Xaml::Documents::Run;
        bool dark=RequestedTheme()==ApplicationTheme::Dark;
        unsigned light[]={0,0x783899,0xa33819,0x326342,0x145e96,0x006f75,0x166534,0xb42318};
        unsigned night[]={0,0xd9a8ff,0xffc29d,0x97c999,0x98ceff,0x6cdcd5,0x86efac,0xff9999};
        std::vector<SolidColorBrush> colors;
        for(int i=0;i<8;++i){
            auto rgb=(dark?night:light)[i];
            colors.emplace_back(Windows::UI::Color{255,(uint8_t)(rgb>>16),(uint8_t)(rgb>>8),(uint8_t)rgb});
        }
        auto view=label(L"",14);
        view.Margin({20,10,20,10});
        view.FontFamily(FontFamily(L"Consolas"));
        view.IsTextSelectionEnabled(true);
        auto lang=syntax::language(language);
        size_t runs=0,consumed=0;
        auto emit=[&](syntax::Color type,std::wstring_view token){
            if(token.empty()||runs>=2200)return;
            Run r;r.Text(S(token));
            if(type!=syntax::Plain&&!highContrast)r.Foreground(colors[type]);
            view.Inlines().Append(r);
            ++runs;consumed+=token.size();
        };
        syntax::scan(text,lang,emit);
        if(consumed<text.size()){
            Run rest;rest.Text(S(std::wstring_view(text).substr(consumed)));
            view.Inlines().Append(rest);
        }
        add(view);
    }
    void markdownText(S text,S base=L"",StackPanel dest=nullptr){
        auto emit=[this,dest](UIElement el){if(dest)append(dest,el);else add(el);};
        using Windows::UI::Xaml::Documents::Run;
        using Windows::UI::Xaml::Documents::Hyperlink;
        if(text.empty())return;
        markdown::Parser parser;
        if(!parser.parse(text)){emit(label(text));return;}
        for(auto& b:parser.output){
            if(b.heading&&!dest){
                std::wstring slug=L"#";
                for(auto& p:b.spans)for(auto c:p.text){
                    if(iswspace(c))slug+=L'-';
                    else if(iswalnum(c)||c==L'_'||c==L'-'||c>=128)slug+=(wchar_t)towlower(c);
                }
                auto key=slug;
                for(unsigned n=1;anchors.count(key);++n)key=slug+L"-"+std::to_wstring(n);
                anchors[key]=list.Items().Size();
            }
            if(b.code){
                std::wstring raw;
                for(auto& p:b.spans)raw+=p.text;
                if(dest){auto code=label(S(raw));code.FontFamily(FontFamily(L"Consolas"));emit(code);}else sourceCode(S(raw),S(b.lang));continue;
            }
            if(b.rule){
                auto rule=label(L"────────────────────────");
                rule.Opacity(.35);rule.Margin({20,0,20,0});emit(rule);continue;
            }
            auto size=b.heading?std::max(16,27-3*(int)b.heading):15;
            auto t=label(L"",size,b.heading!=0);
            t.IsTextSelectionEnabled(true);
            t.Margin({20.+(std::min)(b.indent,5u)*12.,b.heading?14.:4.,20,4});
            if(b.quote)t.Opacity(.8);
            if(b.table)t.FontFamily(FontFamily(L"Consolas"));
            if(b.quote){
                Run quote;quote.Text(L"┃  ");t.Inlines().Append(quote);
            }
            for(auto& p:b.spans){
                Run run;run.Text(p.text);
                if(p.flags&markdown::Bold)run.FontWeight(Windows::UI::Text::FontWeights::Bold());
                if(p.flags&markdown::Italic)run.FontStyle(Windows::UI::Text::FontStyle::Italic);
                if(p.flags&markdown::Mono){
                    run.FontFamily(FontFamily(L"Consolas"));
                    run.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
                }
                if(p.flags&markdown::Strike)run.TextDecorations(Windows::UI::Text::TextDecorations::Strikethrough);
                Uri target{nullptr};
                if(!p.href.empty()){
                    try{
                        auto uri=base.empty()?Uri(p.href):Uri(base,p.href);
                        if(uri.SchemeName()==L"https"&&!uri.Host().empty()&&uri.UserName().empty()&&uri.Password().empty())target=uri;
                    }catch(hresult_error const&){}
                }
                if(target){
                    Hyperlink link;
                    if(p.href.starts_with(L"#")){
                        link.Click([this,key=p.href,target](auto&&,auto&&){
                            auto hit=anchors.find(key);
                            if(hit!=anchors.end()&&hit->second<list.Items().Size())
                                list.ScrollIntoView(list.Items().GetAt(hit->second),ScrollIntoViewAlignment::Leading);
                            else if(!api.offlineOnly)Windows::System::Launcher::LaunchUriAsync(target);
                        });
                    }else link.NavigateUri(target);
                    link.Inlines().Append(run);
                    ToolTipService::SetToolTip(link,box_value(target.AbsoluteUri()));
                    t.Inlines().Append(link);
                }else t.Inlines().Append(run);
            }
            emit(t);
        }
    }
