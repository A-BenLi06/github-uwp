#include "../forms.h"
#include <cassert>
#include <iostream>
bool rejected(std::string s){
    try{forms::Parser().parse(s);return false;}catch(const std::runtime_error&){return true;}
}
int main(){
    auto doc=forms::Parser().parse(R"(name: 故障报告
title: "[BUG] "
labels: [bug, help]
body:
  - type: markdown
    attributes:
      value: |
        # 说明
        按步骤填写
  - type: input
    attributes:
      label: 版本
    validations:
      required: true
  - type: textarea
    attributes: {label: Details, value: "a:b"}
  - type: dropdown
    attributes:
      options: ["one", "two"]
      multiple: true
  - type: checkboxes
    attributes:
      options:
        - label: agree
          required: true
)");
    auto& fields=doc["body"].children;
    assert(doc["name"].value=="故障报告"&&doc["labels"].children.size()==2);
    assert(fields.size()==5&&fields[0]["attributes"]["value"].value=="# 说明\n按步骤填写\n");
    assert(fields[1]["validations"]["required"].yes());
    assert(fields[2]["attributes"]["value"].value=="a:b");
    assert(fields[3]["attributes"]["multiple"].yes());
    assert(fields[4]["attributes"]["options"].children[0]["required"].yes());
    assert(rejected("body: ["));
    assert(rejected("a: &x [*x]"));
    assert(rejected("x: 1\n---\ny: 2"));
    assert(rejected("body: "+std::string(16,'[')+std::string(16,']')));
    assert(rejected(std::string(100001,'a')));
    std::cout<<"Issue Forms parsing, required fields, limits and malformed YAML OK\n";
}
