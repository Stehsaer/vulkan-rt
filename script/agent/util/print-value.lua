function main(content, single_prompt, multi_prompt)
    if type(content) == "table" then
        print(multi_prompt)
        for _, v in ipairs(content) do 
            print(string.format("- %s", v))
        end
    else
        print(string.format(single_prompt, content))
    end
end