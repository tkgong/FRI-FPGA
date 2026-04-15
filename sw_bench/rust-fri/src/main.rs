use std::time::Instant;
use winter_fri::{DefaultProverChannel, FriOptions, FriProver};
use winterfell::math::{fft, fields::f128::BaseElement, FieldElement};
use winterfell::crypto::{hashers::Sha3_256, DefaultRandomCoin};
use winter_rand_utils::rand_vector;

const BLOWUP_FACTOR: usize = 1;

fn main() {
    // FRI parameters
    let folding_factor = 2;
    let max_remainder_size = 32;
    let domain_sizes = vec![ 131072];
    
    let options = FriOptions::new(BLOWUP_FACTOR, folding_factor, max_remainder_size);
    
    for &domain_size in &domain_sizes {
        let evaluations = build_evaluations(domain_size);
        
        println!("Running FRI prover for domain size: {}", domain_size);
        let start = Instant::now();
        run_fri_prover(&options, domain_size, &evaluations);
        let duration = start.elapsed();
        println!("Time taken: {:?}\n", duration);
    }
}

fn run_fri_prover(options: &FriOptions, domain_size: usize, evaluations: &[BaseElement]) {
    let mut prover = FriProver::<_, _, _, Sha3_256<BaseElement>>::new(options.clone());
    let mut channel = DefaultProverChannel::<
        BaseElement,
        Sha3_256<BaseElement>,
        DefaultRandomCoin<Sha3_256<BaseElement>>,
    >::new(domain_size, 32);
    
    prover.build_layers(&mut channel, evaluations.to_vec());
    //prover.build_proof(&mut channel);
    prover.reset();
}

fn build_evaluations(domain_size: usize) -> Vec<BaseElement> {
    let mut p: Vec<BaseElement> = rand_vector(domain_size / BLOWUP_FACTOR);
    p.resize(domain_size, BaseElement::ZERO);
    let twiddles = fft::get_twiddles::<BaseElement>(domain_size);
    fft::evaluate_poly(&mut p, &twiddles);
    p
}